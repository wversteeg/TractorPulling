#include "tp/core/field/live_season.hpp"
#include "tp/data/season/season_loader.hpp"
#include "tp/data/session/run_setup.hpp"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

namespace tp::data {
namespace {

constexpr std::int64_t kSlice = 1'000'000;
constexpr std::uint64_t kSeed = 1;

// The trial pulls at the season's first event, its player pulling to the
// line every time, so that the pull-offs' gear trials count too.
std::size_t trials_at_the_first(const SeasonDefinition& d) {
    const EventDefinition& e = d.event;
    const std::optional<field::LiveSeason> created = field::LiveSeason::create(
        e.rules, e.reference, e.variation, e.class_rules, e.pull_to_pull, d.points, e.game.pullers,
        static_cast<int>(d.rounds.size()), kSeed, e.game.season_guests());
    if (!created) {
        ADD_FAILURE() << "the season was refused";
        return 0;
    }
    const auto season = std::make_unique<field::LiveSeason>(*created);
    if (!season->start_event(venue(e.sled, d.rounds.front().track), season->player().tractor)) {
        ADD_FAILURE() << "the event was refused";
        return 0;
    }
    field::LiveEvent& event = *season->event();
    while (event.turn() != field::LiveEvent::Turn::kFinished) {
        switch (event.turn()) {
            case field::LiveEvent::Turn::kRivals:
                event.advance(kSlice);
                break;
            case field::LiveEvent::Turn::kPlayerPull:
                event.record_player(
                    {.ending = run::Ending::kFullPull, .distance_m = event.full_pull_m()},
                    e.reference.driver.gear);
                break;
            case field::LiveEvent::Turn::kPlayerDecision:
                event.decide_player(event.suggested_keep());
                break;
            case field::LiveEvent::Turn::kFinished:
            case field::LiveEvent::Turn::kFailed:
                ADD_FAILURE() << "the event failed";
                return 0;
        }
    }
    EXPECT_TRUE(event.restorable());
    return event.trials().size();
}

// An event with more trial pulls than it remembers cannot be saved under
// way: every shipped season's stay well below that (the class decides how many,
// hardly the track).
TEST(EventTrials, EveryShippedEventCanBeSavedUnderWay) {
    int seasons = 0;
    for (const auto& file :
         std::filesystem::directory_iterator(std::filesystem::path{TP_DATA_DIR} / "seasons")) {
        SCOPED_TRACE(file.path().filename().string());
        const auto season = load_season(file.path());
        ASSERT_TRUE(season.ok()) << season.error().message;
        const std::size_t trials = trials_at_the_first(season.value());
        EXPECT_GT(trials, 0U);
        EXPECT_LT(trials, field::kMaxTrials / 2);
        ++seasons;
    }
    EXPECT_GT(seasons, 0);
}

}  // namespace
}  // namespace tp::data
