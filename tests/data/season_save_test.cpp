#include "tp/data/season/season_save.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace tp::data {
namespace {

SeasonSave example() {
    SeasonSave save;
    save.season = "res://data/seasons/club_season.toml";
    // Past what a signed 64-bit TOML integer holds.
    save.seed = UINT64_MAX - 1;
    save.tuning = {.ballast_position = 0.35,
                   .rear_tire_pressure_bar = 0.75,
                   .hitch_height_m = 0.47,
                   .fuel_curve = -0.5,
                   .wastegate = 0.1 + 0.2,
                   .water = 0.75,
                   .map = 0.625,
                   .mixture = 0.375};
    save.career = SavedCareer{
        .money_eur = 1234,
        .upgrades = {{.name = "Injection pump", .level = 2},
                     {.name = R"(The "big" tires)", .level = 0}},
        .choices = {{.name = "Turbo",
                     .fitted = "68 mm turbo",
                     .owned = {"68 mm turbo", R"(A "huge" one)"}},
                    {.name = "Gearbox", .fitted = "Stock", .owned = {}}},
        .class_name = "Sport",
        .level_name = "Promo",
        .unlocked_class = R"(Super "stock")",
        .unlocked_level = "Belofte",
        .seasons_on_level = 2,
        .title_on_level = true,
        .other_tractors = {{.class_name = R"(Standard "3.5" t)",
                            .upgrades = {{.name = "Drawbar", .level = 3}},
                            .choices = {},
                            .look = SavedLook{.model = R"(The "Oldtimer")", .paint = "Snow white"},
                            .engine_wear = {{.engine = "Stock", .wear = 0.125}}},
                           {.class_name = "Sport 4.5 t",
                            .upgrades = {},
                            .choices = {{.name = "Turbo", .fitted = "Small", .owned = {"Big"}}},
                            .look = SavedLook{.model = "", .paint = ""},
                            .engine_wear = {}}},
        .look = SavedLook{.model = "Sprint Low", .paint = "Night black"},
        .engine_wear = {{.engine = R"(8.36 l "six")", .wear = 0.1 + 0.2, .lasting = 0.1},
                        {.engine = "", .wear = 0.5}},
        .maintained = true,
        .sponsored = true};
    save.wear = {0.3, 0.0, 0.1 + 0.2};
    save.lasting = {0.0, 0.0, 0.1 + 0.1};
    save.events = {
        {{.puller = 2, .place = 1},
         {.puller = 0, .place = 2},
         {.puller = 1, .place = 3, .disqualified = true},
         {.puller = 3, .place = 4, .guest = true}},
        {{.puller = 0, .place = 1}, {.puller = 1, .place = 1}, {.puller = 2, .place = 3}}};
    return save;
}

// Written and read back, the save is what it was.
TEST(SeasonSave, ReadsBackWhatItWrote) {
    const SeasonSave save = example();
    const Result<SeasonSave> read = parse_season_save(write_season_save(save), "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    const SeasonSave& back = read.value();
    EXPECT_EQ(back.season, save.season);
    EXPECT_EQ(back.seed, save.seed);
    EXPECT_EQ(back.tuning.ballast_position, save.tuning.ballast_position);
    EXPECT_EQ(back.tuning.rear_tire_pressure_bar, save.tuning.rear_tire_pressure_bar);
    EXPECT_EQ(back.tuning.hitch_height_m, save.tuning.hitch_height_m);
    EXPECT_EQ(back.tuning.fuel_curve, save.tuning.fuel_curve);
    EXPECT_EQ(back.tuning.wastegate, save.tuning.wastegate);
    EXPECT_EQ(back.tuning.water, save.tuning.water);
    EXPECT_EQ(back.tuning.map, save.tuning.map);
    EXPECT_EQ(back.tuning.mixture, save.tuning.mixture);
    ASSERT_TRUE(back.career.has_value());
    const SavedCareer career = back.career.value_or(SavedCareer{});
    EXPECT_EQ(career.money_eur, 1234);
    ASSERT_EQ(career.upgrades.size(), 2U);
    EXPECT_EQ(career.upgrades[0].name, "Injection pump");
    EXPECT_EQ(career.upgrades[0].level, 2);
    EXPECT_EQ(career.upgrades[1].name, R"(The "big" tires)");
    EXPECT_EQ(career.upgrades[1].level, 0);
    EXPECT_EQ(career.class_name, "Sport");
    EXPECT_EQ(career.unlocked_class, R"(Super "stock")");
    EXPECT_EQ(career.level_name, "Promo");
    EXPECT_EQ(career.unlocked_level, "Belofte");
    EXPECT_EQ(career.seasons_on_level, 2);
    EXPECT_TRUE(career.title_on_level);
    // The engines' wear to the last bit, the season's and the career's.
    EXPECT_EQ(back.wear, save.wear);
    EXPECT_EQ(back.lasting, save.lasting);
    EXPECT_TRUE(career.maintained);
    ASSERT_EQ(career.engine_wear.size(), 2U);
    EXPECT_EQ(career.engine_wear[0].engine, R"(8.36 l "six")");
    EXPECT_EQ(career.engine_wear[0].wear, 0.1 + 0.2);
    EXPECT_EQ(career.engine_wear[0].lasting, 0.1);
    EXPECT_EQ(career.engine_wear[1].lasting, 0.0);
    EXPECT_EQ(career.engine_wear[1].engine, "");
    ASSERT_EQ(career.other_tractors.size(), 2U);
    ASSERT_EQ(career.other_tractors[0].engine_wear.size(), 1U);
    EXPECT_EQ(career.other_tractors[0].engine_wear[0].wear, 0.125);
    ASSERT_EQ(career.choices.size(), 2U);
    EXPECT_EQ(career.choices[0].name, "Turbo");
    EXPECT_EQ(career.choices[0].fitted, "68 mm turbo");
    EXPECT_EQ(career.choices[0].owned,
              (std::vector<std::string>{"68 mm turbo", R"(A "huge" one)"}));
    EXPECT_EQ(career.choices[1].name, "Gearbox");
    EXPECT_TRUE(career.choices[1].owned.empty());
    // The other classes' tractors, each by its class.
    ASSERT_EQ(career.other_tractors.size(), 2U);
    EXPECT_EQ(career.other_tractors[0].class_name, R"(Standard "3.5" t)");
    ASSERT_EQ(career.other_tractors[0].upgrades.size(), 1U);
    EXPECT_EQ(career.other_tractors[0].upgrades[0].name, "Drawbar");
    EXPECT_EQ(career.other_tractors[0].upgrades[0].level, 3);
    EXPECT_TRUE(career.other_tractors[0].choices.empty());
    EXPECT_EQ(career.other_tractors[1].class_name, "Sport 4.5 t");
    ASSERT_EQ(career.other_tractors[1].choices.size(), 1U);
    EXPECT_EQ(career.other_tractors[1].choices[0].fitted, "Small");
    EXPECT_EQ(career.other_tractors[1].choices[0].owned, (std::vector<std::string>{"Big"}));
    // Each tractor's model and paint: a model of "" not bought yet.
    ASSERT_TRUE(career.look.has_value());
    EXPECT_EQ(career.look.value_or(SavedLook{}).model, "Sprint Low");
    EXPECT_EQ(career.look.value_or(SavedLook{}).paint, "Night black");
    EXPECT_EQ(career.other_tractors[0].look.value_or(SavedLook{}).model, R"(The "Oldtimer")");
    EXPECT_EQ(career.other_tractors[0].look.value_or(SavedLook{}).paint, "Snow white");
    ASSERT_TRUE(career.other_tractors[1].look.has_value());
    EXPECT_EQ(career.other_tractors[1].look.value_or(SavedLook{.model = "x", .paint = "x"}).model,
              "");
    ASSERT_EQ(back.events.size(), save.events.size());
    for (std::size_t e = 0; e < save.events.size(); ++e) {
        ASSERT_EQ(back.events[e].size(), save.events[e].size()) << e;
        for (std::size_t i = 0; i < save.events[e].size(); ++i) {
            EXPECT_EQ(back.events[e][i].puller, save.events[e][i].puller) << e << ' ' << i;
            EXPECT_EQ(back.events[e][i].place, save.events[e][i].place) << e << ' ' << i;
            EXPECT_EQ(back.events[e][i].disqualified, save.events[e][i].disqualified)
                << e << ' ' << i;
            EXPECT_EQ(back.events[e][i].guest, save.events[e][i].guest) << e << ' ' << i;
        }
    }
}

// The event under way: every kind of line, each number to the last bit.
TEST(SeasonSave, KeepsTheEventUnderWay) {
    SeasonSave save = example();
    using event::PullKind;
    save.started =
        SavedEvent{.upgrades = {{.name = "Injection pump", .level = 1}},
                   .choices = {{.name = "Turbo", .fitted = "Stock", .owned = {"68 mm turbo"}}},
                   .tuning = {.ballast_position = 0.1 + 0.2,
                              .rear_tire_pressure_bar = 0.9,
                              .hitch_height_m = 0.4,
                              .fuel_curve = 0.25,
                              .map = 0.5},
                   .start_y_m = -0.7,
                   .trials = {0.1 + 0.2, 100.0, 0.0},
                   .log = {{.pull = {.puller = 3, .kind = PullKind::kTest},
                            .reached_m = 87.1 + 0.2,
                            .gear = 6,
                            .wear_after = 0.1 + 0.2},
                           {.deciding = 3, .keep = true},
                           {.pull = {.puller = 0}, .moved_back = 6},
                           {.pull = {.puller = 1}, .disqualified = true, .gear = 5},
                           {.pull = {.puller = 2, .kind = PullKind::kRepull},
                            .reached_m = 60.0,
                            .gear = 4,
                            .breakage = engine::Breakage::kHeadGasket},
                           {.pull = {.puller = 0, .kind = PullKind::kPullOff, .pull_off_round = 2},
                            .withdrew = true,
                            .hooked_on = true,
                            .left_mid_pull = true,
                            .wear_after = 0.5}}};
    const Result<SeasonSave> read = parse_season_save(write_season_save(save), "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    ASSERT_TRUE(read.value().started.has_value());
    const SavedEvent back = read.value().started.value_or(SavedEvent{});
    const SavedEvent was = save.started.value_or(SavedEvent{});
    EXPECT_EQ(back.start_y_m, was.start_y_m);
    EXPECT_EQ(back.trials, was.trials);
    EXPECT_EQ(back.tuning.ballast_position, was.tuning.ballast_position);
    EXPECT_EQ(back.tuning.fuel_curve, was.tuning.fuel_curve);
    EXPECT_EQ(back.tuning.map, was.tuning.map);
    ASSERT_EQ(back.upgrades.size(), 1U);
    EXPECT_EQ(back.upgrades[0].level, 1);
    ASSERT_EQ(back.choices.size(), 1U);
    EXPECT_EQ(back.choices[0].owned, was.choices[0].owned);
    ASSERT_EQ(back.log.size(), was.log.size());
    EXPECT_EQ(field::log_hash(back.log), field::log_hash(was.log));
    for (std::size_t i = 0; i < was.log.size(); ++i) {
        EXPECT_EQ(back.log[i].hooked_on, was.log[i].hooked_on) << i;
        EXPECT_EQ(back.log[i].left_mid_pull, was.log[i].left_mid_pull) << i;
    }
    // The season before it stays as it was, and without one there is none.
    EXPECT_EQ(read.value().events.size(), save.events.size());
    const Result<SeasonSave> between = parse_season_save(write_season_save(example()), "s.toml");
    ASSERT_TRUE(between);
    EXPECT_FALSE(between.value().started.has_value());
}

TEST(SeasonSave, RefusesABrokenEventUnderWay) {
    SeasonSave save = example();
    save.started = SavedEvent{.upgrades = {},
                              .choices = {},
                              .tuning = {.rear_tire_pressure_bar = 0.9},
                              .trials = {12.5},
                              .log = {{.pull = {.puller = 1}, .reached_m = 20.0, .gear = 5},
                                      {.deciding = 1, .keep = true}}};
    const std::string text = write_season_save(save);
    ASSERT_TRUE(parse_season_save(text, "s.toml"));
    const std::initializer_list<std::pair<std::string, std::string>> breaks = {
        {"kind = \"competition\"", "kind = \"sprint\""}, {"puller = 1, kind", "puller = 99, kind"},
        {"reached_m = 20.0", "reached_m = nan"},         {"deciding = 1", "deciding = 99"},
        {"trials = [12.5]", "trials = [\"far\"]"},       {"trials = [12.5]", "trials = 12.5"},
        {"start_y_m = 0.0", "start_y_m = inf"}};
    for (const auto& [was, broken] : breaks) {
        SCOPED_TRACE(broken);
        std::string bad = text;
        const std::size_t at = bad.find(was);
        ASSERT_NE(at, std::string::npos);
        bad.replace(at, was.size(), broken);
        EXPECT_FALSE(parse_season_save(bad, "s.toml"));
    }
}

// Quotes and backslashes in the season's name, and a tuning value with
// every digit, read back as written.
TEST(SeasonSave, KeepsAwkwardTextAndExactNumbers) {
    SeasonSave save = example();
    save.season = R"(C:\games\"club" season.toml)";
    save.tuning.ballast_position = 0.1 + 0.2;
    save.tuning.rear_tire_pressure_bar = 1.0;
    const Result<SeasonSave> read = parse_season_save(write_season_save(save), "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    EXPECT_EQ(read.value().season, save.season);
    EXPECT_EQ(read.value().tuning.ballast_position, save.tuning.ballast_position);
    EXPECT_EQ(read.value().tuning.rear_tire_pressure_bar, 1.0);
}

// A season before its first event has no events to list.
TEST(SeasonSave, ANewSeasonHasNoEvents) {
    SeasonSave save = example();
    save.events.clear();
    const Result<SeasonSave> read = parse_season_save(write_season_save(save), "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    EXPECT_TRUE(read.value().events.empty());
}

// A puller who left an event keeps their DNF or DNS: a DNS scores nothing
// once the season is picked up again.
TEST(SeasonSave, KeepsALeavingFromTheEvent) {
    SeasonSave save = example();
    save.events = {{{.puller = 1, .place = 1},
                    {.puller = 2, .place = 2, .withdrawn = true},
                    {.puller = 0, .place = 3, .withdrawn = true, .did_not_start = true}}};
    const Result<SeasonSave> read = parse_season_save(write_season_save(save), "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    const std::vector<event::Standing>& standings = read.value().events.at(0);
    EXPECT_FALSE(standings[0].withdrawn);
    EXPECT_TRUE(standings[1].withdrawn);
    EXPECT_FALSE(standings[1].did_not_start);
    EXPECT_TRUE(standings[2].withdrawn);
    EXPECT_TRUE(standings[2].did_not_start);
}

std::string error_of(const std::string& text) {
    const Result<SeasonSave> read = parse_season_save(text, "season.toml");
    return read ? std::string{} : read.error().message;
}

constexpr const char* kHead = R"(version = 1
season = "res://data/seasons/club_season.toml"
seed = "7"
[tuning]
ballast_position = 0.5
rear_tire_pressure_bar = 1.0
)";

// A save from before the garage reads as a career not yet begun.
TEST(SeasonSave, ReadsASaveFromBeforeTheGarage) {
    const Result<SeasonSave> read = parse_season_save(kHead, "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    EXPECT_FALSE(read.value().career.has_value());
}

// A version 2 save's career is in the career's first class.
TEST(SeasonSave, ReadsASaveFromBeforeTheClasses) {
    std::string version_2 = kHead;
    version_2.replace(0, 11, "version = 2");
    const Result<SeasonSave> read =
        parse_season_save(version_2 + "[career]\nmoney_eur = 5\n", "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    ASSERT_TRUE(read.value().career.has_value());
    const SavedCareer career = read.value().career.value_or(SavedCareer{});
    EXPECT_EQ(career.money_eur, 5);
    EXPECT_EQ(career.class_name, "");
    EXPECT_EQ(career.unlocked_class, "");
}

// A version 3 save's career is at its classes' first levels.
TEST(SeasonSave, ReadsASaveFromBeforeTheLevels) {
    std::string version_3 = kHead;
    version_3.replace(0, 11, "version = 3");
    const Result<SeasonSave> read = parse_season_save(
        version_3 + "[career]\nmoney_eur = 5\nclass = \"Sport\"\nunlocked = \"Sport\"\n",
        "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    const SavedCareer career = read.value().career.value_or(SavedCareer{});
    EXPECT_EQ(career.class_name, "Sport");
    EXPECT_EQ(career.level_name, "");
    EXPECT_EQ(career.unlocked_level, "");
    EXPECT_EQ(career.seasons_on_level, 0);
    EXPECT_FALSE(career.title_on_level);
}

// A version 5 save has no other class's tractor: the career goes on with
// the one it pulls.
TEST(SeasonSave, ReadsASaveFromBeforeEachClassKeptItsTractor) {
    std::string text = write_season_save(example());
    const std::string head = "version = " + std::to_string(kSeasonSaveVersion);
    ASSERT_NE(text.find(head), std::string::npos);
    text.replace(text.find(head), head.size(), "version = 5");
    const Result<SeasonSave> read = parse_season_save(text, "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    const SavedCareer career = read.value().career.value_or(SavedCareer{});
    EXPECT_TRUE(career.other_tractors.empty());
    EXPECT_EQ(career.upgrades.size(), 2U);
}

// A version 6 save has no models: each tractor is the one the player had
// before there were dealers (data::career_from_names makes it the
// dealer's first model).
TEST(SeasonSave, ReadsASaveFromBeforeTheDealers) {
    std::string text = write_season_save(example());
    const std::string head = "version = " + std::to_string(kSeasonSaveVersion);
    text.replace(text.find(head), head.size(), "version = 6");
    const Result<SeasonSave> read = parse_season_save(text, "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    const SavedCareer career = read.value().career.value_or(SavedCareer{});
    EXPECT_FALSE(career.look.has_value());
    ASSERT_EQ(career.other_tractors.size(), 2U);
    EXPECT_FALSE(career.other_tractors[0].look.has_value());
    EXPECT_EQ(career.upgrades.size(), 2U);
    // Written again, they stay tractors from before the dealers (the
    // dealer's first model), not tractors still to buy.
    const Result<SeasonSave> again =
        parse_season_save(write_season_save(read.value()), "season.toml");
    ASSERT_TRUE(again) << again.error().message;
    const SavedCareer kept = again.value().career.value_or(SavedCareer{});
    EXPECT_FALSE(kept.look.has_value());
    ASSERT_EQ(kept.other_tractors.size(), 2U);
    EXPECT_FALSE(kept.other_tractors[0].look.has_value());
    EXPECT_FALSE(kept.other_tractors[1].look.has_value());
    // A model without its paint, or the other way round, is refused.
    std::string no_paint = write_season_save(example());
    no_paint.replace(no_paint.find("paint = \"Night black\"\n"), 22, "");
    EXPECT_NE(error_of(no_paint).find("season.toml: career: a tractor needs both its model"),
              std::string::npos)
        << error_of(no_paint);
    std::string no_model = write_season_save(example());
    no_model.replace(no_model.find("model = \"\"\n"), 11, "");
    EXPECT_NE(error_of(no_model).find("career.tractors: a tractor needs both its model"),
              std::string::npos)
        << error_of(no_model);
}

// An engine's wear is 0 to below 1 (a worn-out engine is rebuilt), the
// season's and the career's.
TEST(SeasonSave, RefusesAWearOutOfRange) {
    const std::string text = write_season_save(example());
    const auto spoilt = [&](std::string_view from, std::string_view to) {
        std::string out = text;
        out.replace(out.find(from), from.size(), to);
        return error_of(out);
    };
    EXPECT_NE(spoilt("wear = [0.29999", "wear = [1.0, 0.29999").find("season.toml: wear"),
              std::string::npos);
    EXPECT_NE(spoilt("wear = 0.5,", "wear = -0.5,").find("career.engine_wear"), std::string::npos);
    EXPECT_NE(spoilt("lasting = 0.10000", "lasting = 0.40000").find("career.engine_wear"),
              std::string::npos)
        << "a lasting wear above the wear";
    EXPECT_NE(
        spoilt("lasting = 0.10000000000000001", "lasting = \"some\"").find("career.engine_wear"),
        std::string::npos);
    EXPECT_NE(spoilt("lasting = [0.0, 0.0, 0.2", "lasting = [0.5, 0.0, 0.2").find("lasting"),
              std::string::npos)
        << "a competitor's lasting wear above their wear";
    EXPECT_NE(spoilt("lasting = [0.0,", "lasting = [0.0, 0.0, 0.0, 0.0,").find("lasting"),
              std::string::npos)
        << "more lasting wear than wear";
    EXPECT_NE(spoilt("maintained = true", "maintained = 1").find("career.maintained"),
              std::string::npos);
    EXPECT_NE(spoilt("{ engine = \"Stock\", wear", "{ wear").find("career.tractors.engine_wear"),
              std::string::npos);
    EXPECT_NE(spoilt("{ engine = \"\", wear", "{ engine = \"8.36 l \\\"six\\\"\", wear")
                  .find("listed twice"),
              std::string::npos);
}

// Version 10 adds the lasting wear and whether the player has maintained;
// an older save has none (all of the wear maintenance may take off) and
// may maintain.
TEST(SeasonSave, ReadsASaveFromBeforeTheLastingWear) {
    std::string text = write_season_save(example());
    const std::string head = "version = " + std::to_string(kSeasonSaveVersion);
    text.replace(text.find(head), head.size(), "version = 9");
    for (const char* line : {"lasting = [", "maintained = "}) {
        const std::size_t at = text.find(line);
        text.erase(at, text.find('\n', at) + 1 - at);
    }
    const std::string lasting = ", lasting = 0.10000";
    const std::size_t at = text.find(lasting);
    text.erase(at, text.find(' ', at + lasting.size() - 1) - at);
    const Result<SeasonSave> read = parse_season_save(text, "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    EXPECT_TRUE(read.value().lasting.empty());
    const SavedCareer career = read.value().career.value_or(SavedCareer{});
    EXPECT_FALSE(career.maintained);
    ASSERT_FALSE(career.engine_wear.empty());
    EXPECT_EQ(career.engine_wear[0].lasting, 0.0);
    EXPECT_EQ(career.engine_wear[0].wear, 0.1 + 0.2);
}

// Version 11 adds the sponsor of a career's first event: a career from
// before it is under way, and gets none.
TEST(SeasonSave, KeepsWhetherTheSponsorHasPaid) {
    SeasonSave save = example();
    SavedCareer unpaid = save.career.value_or(SavedCareer{});
    EXPECT_TRUE(unpaid.sponsored);
    unpaid.sponsored = false;
    save.career = unpaid;
    const std::string text = write_season_save(save);
    const Result<SeasonSave> read = parse_season_save(text, "season.toml");
    ASSERT_TRUE(read) << read.error().message;
    ASSERT_TRUE(read.value().career.has_value());
    EXPECT_FALSE(read.value().career.value_or(SavedCareer{}).sponsored);

    const std::string line = "sponsored = false\n";
    std::string without = text;
    without.erase(without.find(line), line.size());
    EXPECT_NE(error_of(without).find("career.sponsored"), std::string::npos);
    const std::string head = "version = " + std::to_string(kSeasonSaveVersion);
    without.replace(without.find(head), head.size(), "version = 10");
    const Result<SeasonSave> older = parse_season_save(without, "season.toml");
    ASSERT_TRUE(older) << older.error().message;
    EXPECT_TRUE(older.value().career.value_or(SavedCareer{}).sponsored);
}

// Version 9 adds the engine's settings, each within its range; an older
// save has the engine as it comes.
TEST(SeasonSave, KeepsTheEngineSettings) {
    const std::string text = write_season_save(example());
    const auto spoilt = [&](std::string_view from, std::string_view to) {
        std::string out = text;
        out.replace(out.find(from), from.size(), to);
        return error_of(out);
    };
    EXPECT_NE(spoilt("fuel_curve = -0.5", "fuel_curve = -1.5").find("tuning.fuel_curve"),
              std::string::npos);
    EXPECT_NE(spoilt("wastegate = 0.3", "wastegate = 1.3").find("tuning.wastegate"),
              std::string::npos);
    EXPECT_NE(spoilt("water = 0.75", "water = -0.75").find("tuning.water"), std::string::npos);
    EXPECT_NE(spoilt("water = 0.75\n", "").find("tuning.water"), std::string::npos);
    EXPECT_NE(spoilt("map = 0.625", "map = 1.5").find("tuning.map"), std::string::npos);
    const Result<SeasonSave> soft = parse_season_save(
        std::string{text}.replace(text.find("map = 0.625\n"), 12, ""), "season.toml");
    ASSERT_TRUE(soft) << soft.error().message;
    EXPECT_EQ(soft.value().tuning.map, 0.0) << "a save from before the map: the soft map";
    EXPECT_NE(spoilt("mixture = 0.375", "mixture = 1.5").find("tuning.mixture"), std::string::npos);
    const Result<SeasonSave> rich = parse_season_save(
        std::string{text}.replace(text.find("mixture = 0.375\n"), 16, ""), "season.toml");
    ASSERT_TRUE(rich) << rich.error().message;
    EXPECT_EQ(rich.value().tuning.mixture, 0.0) << "a save from before the mixture: its own";

    std::string version_8 = text;
    const std::string head = "version = " + std::to_string(kSeasonSaveVersion);
    version_8.replace(version_8.find(head), head.size(), "version = 8");
    for (const char* line : {"fuel_curve = -0.5\n", "wastegate = 0.3", "water = 0.75\n"}) {
        const std::size_t at = version_8.find(line);
        version_8.erase(at, version_8.find('\n', at) + 1 - at);
    }
    const Result<SeasonSave> older = parse_season_save(version_8, "season.toml");
    ASSERT_TRUE(older) << older.error().message;
    EXPECT_EQ(older.value().tuning.fuel_curve, 0.0);
    EXPECT_EQ(older.value().tuning.wastegate, 0.0);
    EXPECT_EQ(older.value().tuning.water, 0.0);
    EXPECT_EQ(older.value().tuning.hitch_height_m, 0.47);
}

// The game tells a save it is too old for from one that is damaged.
TEST(SeasonSave, KnowsANewerGamesSave) {
    const std::string newer = "version = " + std::to_string(kSeasonSaveVersion + 1);
    EXPECT_TRUE(is_newer_season_save(newer));
    std::string with_the_rest = kHead;
    with_the_rest.replace(0, 11, newer);
    EXPECT_TRUE(is_newer_season_save(with_the_rest));
    EXPECT_FALSE(is_newer_season_save(write_season_save(example())));
    EXPECT_FALSE(is_newer_season_save(""));
    EXPECT_FALSE(is_newer_season_save("version = \"12\""));
    EXPECT_FALSE(is_newer_season_save(newer + "\n[career"));
}

TEST(SeasonSave, RefusesNonsense) {
    EXPECT_EQ(error_of(kHead), "");
    std::string other_version = kHead;
    other_version.replace(0, 11, "version = 12");
    EXPECT_NE(error_of(other_version).find("season.toml: version: must be from 1 to 11"),
              std::string::npos)
        << error_of(other_version);
    std::string version_2 = kHead;
    version_2.replace(0, 11, "version = 2");
    EXPECT_NE(error_of(version_2).find("career.money_eur"), std::string::npos)
        << error_of(version_2);
    for (const char* career :
         {"[career]\nmoney_eur = -1\n", "[career]\nmoney_eur = 5\nupgrades = [{ name = \"x\" }]\n",
          "[career]\nmoney_eur = 5\nupgrades = [{ name = \"x\", level = -1 }]\n"}) {
        EXPECT_NE(error_of(version_2 + career).find("season.toml: career"), std::string::npos)
            << career << ": " << error_of(version_2 + career);
    }
    EXPECT_EQ(error_of(version_2 + "[career]\nmoney_eur = 5\n"), "");
    // Version 3 names the player's class and the highest one open.
    std::string version_3 = kHead;
    version_3.replace(0, 11, "version = 3");
    EXPECT_NE(
        error_of(version_3 + "[career]\nmoney_eur = 5\nunlocked = \"\"\n").find("career.class"),
        std::string::npos);
    EXPECT_NE(
        error_of(version_3 + "[career]\nmoney_eur = 5\nclass = \"\"\n").find("career.unlocked"),
        std::string::npos);
    EXPECT_EQ(error_of(version_3 + "[career]\nmoney_eur = 5\nclass = \"\"\nunlocked = \"\"\n"), "");
    // Version 4 adds the levels.
    std::string version_4 = kHead;
    version_4.replace(0, 11, "version = 4");
    const std::string classes = "[career]\nmoney_eur = 5\nclass = \"\"\nunlocked = \"\"\n";
    const std::string seasons = "seasons_on_level = 1\ntitle_on_level = false\n";
    EXPECT_NE(
        error_of(version_4 + classes + "unlocked_level = \"\"\n" + seasons).find("career.level"),
        std::string::npos);
    EXPECT_NE(
        error_of(version_4 + classes + "level = \"\"\n" + seasons).find("career.unlocked_level"),
        std::string::npos);
    const std::string levels = classes + "level = \"\"\nunlocked_level = \"\"\n";
    EXPECT_EQ(error_of(version_4 + levels + seasons), "");
    EXPECT_NE(
        error_of(version_4 + levels + "title_on_level = false\n").find("career.seasons_on_level"),
        std::string::npos);
    EXPECT_NE(error_of(version_4 + levels + "seasons_on_level = -1\ntitle_on_level = false\n")
                  .find("career.seasons_on_level"),
              std::string::npos);
    EXPECT_NE(error_of(version_4 + levels + "seasons_on_level = 11\ntitle_on_level = false\n")
                  .find("career.seasons_on_level: must be 0 to 10"),
              std::string::npos);
    EXPECT_NE(error_of(version_4 + levels + "seasons_on_level = 1\n").find("career.title_on_level"),
              std::string::npos);
    // Version 5 adds the garage's choices; a version 4 save has none.
    const Result<SeasonSave> before_choices =
        parse_season_save(version_4 + levels + seasons, "season.toml");
    ASSERT_TRUE(before_choices && before_choices.value().career.has_value());
    EXPECT_TRUE(before_choices.value().career.value_or(SavedCareer{}).choices.empty());
    std::string version_5 = kHead;
    version_5.replace(0, 11, "version = 5");
    // Version 5 adds the hitch's height to the tuning.
    EXPECT_NE(
        error_of(version_5 + levels + seasons + "choices = []\n").find("tuning.hitch_height_m"),
        std::string::npos);
    const std::string pressure_line = "rear_tire_pressure_bar = 1.0\n";
    version_5.replace(version_5.find(pressure_line), pressure_line.size(),
                      pressure_line + "hitch_height_m = 0.45\n");
    std::string low_hitch = version_5;
    low_hitch.replace(low_hitch.find("0.45"), 4, "-0.1");
    EXPECT_NE(error_of(low_hitch + levels + seasons + "choices = []\n")
                  .find("tuning.hitch_height_m: must be"),
              std::string::npos);
    const std::string head_5 = version_5 + levels + seasons;
    EXPECT_NE(error_of(head_5).find("career.choices"), std::string::npos);
    EXPECT_EQ(error_of(head_5 + "choices = []\n"), "");
    EXPECT_EQ(error_of(head_5 + "choices = [{ name = \"T\", fitted = \"A\", owned = [] }]\n"), "");
    for (const char* choices : {"choices = [{ name = \"T\", owned = [] }]\n",
                                "choices = [{ name = \"T\", fitted = \"A\" }]\n",
                                "choices = [{ fitted = \"A\", owned = [] }]\n",
                                "choices = [{ name = \"T\", fitted = \"A\", owned = [1] }]\n"}) {
        EXPECT_NE(error_of(head_5 + choices).find("season.toml: career.choices"), std::string::npos)
            << choices << ": " << error_of(head_5 + choices);
    }
    std::string bad_seed = kHead;
    bad_seed.replace(bad_seed.find("\"7\""), 3, "\"-7\"");
    EXPECT_NE(error_of(bad_seed).find("seed"), std::string::npos) << error_of(bad_seed);
    std::string huge_seed = kHead;
    huge_seed.replace(huge_seed.find("\"7\""), 3, "\"99999999999999999999\"");
    EXPECT_NE(error_of(huge_seed).find("seed"), std::string::npos) << error_of(huge_seed);
    EXPECT_NE(error_of("version = 1\n").find("season"), std::string::npos);
    EXPECT_NE(error_of(std::string{kHead} + "[[events]]\n").find("standings"), std::string::npos);
    EXPECT_NE(
        error_of(std::string{kHead} +
                 "[[events]]\nstandings = [{ puller = 0, place = 0, disqualified = false }]\n")
            .find("events.standings"),
        std::string::npos);
    EXPECT_NE(error_of(std::string{kHead} + "[[events]]\nstandings = [{ puller = 0 }]\n")
                  .find("events.standings"),
              std::string::npos);
    for (const auto& [from, to] : std::initializer_list<std::pair<const char*, const char*>>{
             {"ballast_position = 0.5", "ballast_position = nan"},
             {"ballast_position = 0.5", "ballast_position = 1.5"},
             {"ballast_position = 0.5", "ballast_position = -0.1"},
             {"rear_tire_pressure_bar = 1.0", "rear_tire_pressure_bar = inf"},
             {"rear_tire_pressure_bar = 1.0", "rear_tire_pressure_bar = -1.0"}}) {
        std::string text = kHead;
        text.replace(text.find(from), std::string{from}.size(), to);
        EXPECT_NE(error_of(text).find("season.toml: tuning."), std::string::npos)
            << to << ": " << error_of(text);
    }
    EXPECT_NE(error_of("version = [").find("season.toml:1"), std::string::npos)
        << error_of("version = [");
}

}  // namespace
}  // namespace tp::data
