#include "tp/core/engine/engine.hpp"
#include "tp/core/engine/wear.hpp"
#include "tp/core/field/live.hpp"
#include "tp/core/field/play.hpp"
#include "tp/data/event/event_loader.hpp"
#include "tp/data/track/track_loader.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>

namespace tp::field {
namespace {

// Few pullers and two gears, so the debug build plays the events quickly.
constexpr int kPullers = 6;
constexpr std::uint64_t kSeed = 2026;
// The step budget per advance(), about a game frame's worth.
constexpr std::int64_t kSlice = 5000;

struct EventSetup {
    event::Rules rules;
    Venue venue;
    Field field;
    Variation variation;
    PullToPull pull_to_pull;
    std::array<int, event::kMaxPullers> order{};

    [[nodiscard]] std::span<const int> running_order() const {
        return {order.data(), static_cast<std::size_t>(field.count)};
    }
};

// The shipped club event, with a smaller field, on its own track or on
// `track_file` (in data/tracks); throws if it cannot load.
EventSetup shipped(const char* track_file = nullptr) {
    auto definition =
        data::load_event(std::filesystem::path{TP_DATA_DIR} / "events" / "club_pull.toml");
    if (!definition) {
        throw std::runtime_error("cannot load the club event");
    }
    data::EventDefinition d = definition.value();
    if (track_file != nullptr) {
        auto track = data::load_track(std::filesystem::path{TP_DATA_DIR} / "tracks" / track_file);
        if (!track) {
            throw std::runtime_error("cannot load the track");
        }
        d.track = track.value();
    }
    Variation variation = d.variation;
    variation.lowest_gear = 5;
    const auto field = generate(d.reference, variation, d.class_rules, kPullers, d.seed);
    if (!field) {
        throw std::runtime_error("cannot generate the field");
    }
    EventSetup setup{.rules = d.rules,
                     .venue = {.track = d.track.ground,
                               .sled = sled::with_conditions(d.sled, d.track.sled),
                               .max_duration_s = d.track.rules.max_duration_s,
                               .lane_width_m = d.track.rules.lane_width_m},
                     .field = *field,
                     .variation = variation,
                     .pull_to_pull = d.pull_to_pull};
    setup.order = event::running_order(kPullers, d.seed + 1);
    return setup;
}

// The live event with `player` pulling as play_event's scripted puller did:
// each of their pulls and decisions from `played`'s log, in turn.
std::unique_ptr<LiveEvent> replay(const EventSetup& s, const PlayedEvent& played, int player) {
    std::optional<LiveEvent> created = LiveEvent::create(
        s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), player, kSeed);
    if (!created.has_value()) {
        ADD_FAILURE() << "the live event refused the setup";
        return nullptr;
    }
    auto live = std::make_unique<LiveEvent>(*created);
    std::size_t next = 0;
    // The player's next line in the scripted log.
    const auto players_line = [&](bool decision) -> const LogEntry* {
        for (; next < played.log_size; ++next) {
            const LogEntry& entry = played.log[next];
            const bool is_decision = entry.deciding >= 0;
            const int who = is_decision ? entry.deciding : entry.pull.puller;
            if (who == player && is_decision == decision) {
                return &played.log[next++];
            }
        }
        return nullptr;
    };
    for (int guard = 0; guard < 100'000; ++guard) {
        switch (live->turn()) {
            case LiveEvent::Turn::kRivals: {
                const std::int64_t steps = live->advance(kSlice);
                EXPECT_LE(steps, kSlice);
                break;
            }
            case LiveEvent::Turn::kPlayerPull: {
                const LogEntry* line = players_line(false);
                if (line == nullptr) {
                    ADD_FAILURE() << "the scripted event has no such pull";
                    return live;
                }
                const std::optional<event::Pull> pull = live->pending_pull();
                if (!pull.has_value()) {
                    ADD_FAILURE() << "no pull pending for the player";
                    return live;
                }
                EXPECT_EQ(pull->kind, line->pull.kind);
                const run::Result result{.ending = line->disqualified ? run::Ending::kOutOfBounds
                                                                      : run::Ending::kStalled,
                                         .distance_m = line->reached_m};
                live->record_player(result, line->gear);
                break;
            }
            case LiveEvent::Turn::kPlayerDecision: {
                const LogEntry* line = players_line(true);
                if (line == nullptr) {
                    ADD_FAILURE() << "the scripted event has no such decision";
                    return live;
                }
                live->decide_player(line->keep);
                break;
            }
            case LiveEvent::Turn::kFinished:
            case LiveEvent::Turn::kFailed:
                return live;
        }
    }
    ADD_FAILURE() << "the live event did not finish";
    return live;
}

// The live event with `player` pulling as `played`'s scripted puller did
// is `played`, line for line.
void expect_live_is_played(const EventSetup& s, const PlayedEvent& played, int player) {
    SCOPED_TRACE(player);
    const std::unique_ptr<LiveEvent> live = replay(s, played, player);
    ASSERT_NE(live, nullptr);
    ASSERT_EQ(live->turn(), LiveEvent::Turn::kFinished) << "player " << player;
    ASSERT_EQ(live->log().size(), played.log_size) << "player " << player;
    for (std::size_t i = 0; i < played.log_size; ++i) {
        const LogEntry& a = played.log[i];
        const LogEntry& b = live->log()[i];
        EXPECT_EQ(a.deciding, b.deciding) << i;
        EXPECT_EQ(a.keep, b.keep) << i;
        EXPECT_EQ(a.pull.puller, b.pull.puller) << i;
        EXPECT_EQ(a.pull.kind, b.pull.kind) << i;
        EXPECT_EQ(a.reached_m, b.reached_m) << i;
        EXPECT_EQ(a.outcome.change, b.outcome.change) << i;
        EXPECT_EQ(a.outcome.steps, b.outcome.steps) << i;
        EXPECT_EQ(a.full_pull_m, b.full_pull_m) << i;
        EXPECT_EQ(a.knives, b.knives) << i;
        if (a.deciding < 0 && a.pull.puller != player) {
            EXPECT_EQ(a.gear, b.gear) << i;
        }
    }
    for (int p = 0; p < kPullers; ++p) {
        if (p != player) {
            EXPECT_EQ(live->gear(p), played.gears[static_cast<std::size_t>(p)]) << p;
        }
    }
    event::Event ended = played.event;
    const auto expected = ended.standings();
    const auto actual = live->standings();
    ASSERT_EQ(actual.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        EXPECT_EQ(actual[i].puller, expected[i].puller) << i;
        EXPECT_EQ(actual[i].place, expected[i].place) << i;
        EXPECT_EQ(actual[i].distance_m, expected[i].distance_m) << i;
    }
}

// With the player pulling what the scripted puller pulled, the live event
// is play_event's, line for line: the rivals' gears, every pull (each from
// where its crew put the sled), the operator's verdicts, the decisions and
// the standings. So the game's event is the tools' event, whoever the
// player is: on the even club track and on one with hard and weak spots.
// The pull-offs on a sled made heavier are pulled in the gears the rivals
// pick again for it (gears_again), the player's guess drawn and unused.
TEST(LiveEvent, IsPlayEventWithThePlayerPullingAsScripted) {
    for (const char* track_file : {static_cast<const char*>(nullptr), "dry_hard_clay.toml"}) {
        SCOPED_TRACE(track_file == nullptr ? "the club track" : track_file);
        const EventSetup s = shipped(track_file);
        const std::optional<PlayedEvent> scripted = play_event(
            s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), kSeed);
        if (!scripted.has_value()) {
            FAIL() << "play_event refused the setup";
        }
        const auto played = std::make_unique<PlayedEvent>(*scripted);
        // A pull-off on a sled heavier than the first pull's: where the
        // rivals pick their gear again.
        bool heavier_pull_off = false;
        for (std::size_t i = 0; i < played->log_size; ++i) {
            const LogEntry& e = played->log[i];
            heavier_pull_off =
                heavier_pull_off || (e.deciding < 0 && e.pull.kind == event::PullKind::kPullOff &&
                                     e.knives > played->log[0].knives);
        }
        EXPECT_TRUE(heavier_pull_off) << "the event reaches a heavier pull-off";
        for (int player = 0; player < kPullers; ++player) {
            expect_live_is_played(s, *played, player);
        }
    }
}

// The rivals set their engines as play_event's do (engine_for_the_day),
// a trial pull at a time, and the player's guesses are drawn unused: with
// half the field's engines given a fuel curve to set, the player one of
// them or not, the live event is still play_event's.
TEST(LiveEvent, IsPlayEventWithTheRivalsSettingTheirEngines) {
    EventSetup s = shipped();
    for (int i = 0; i < kPullers; i += 2) {
        s.field.pullers[static_cast<std::size_t>(i)].tractor.engine.settings.fuel_curve_tilt = 0.15;
    }
    const std::optional<PlayedEvent> scripted = play_event(
        s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), kSeed);
    if (!scripted.has_value()) {
        FAIL() << "play_event refused the setup";
    }
    const auto played = std::make_unique<PlayedEvent>(*scripted);
    for (const int player : {0, 1}) {
        expect_live_is_played(s, *played, player);
    }
}

// The rivals' work stops for the player: the player's pull waits until
// it is recorded, whatever the budget, and the pull asks for the event's
// sled and a run past the line.
TEST(LiveEvent, WaitsForThePlayer) {
    const EventSetup s = shipped();
    const int player = s.order[0];  // the first to pull: the test puller
    std::optional<LiveEvent> created = LiveEvent::create(
        s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), player, kSeed);
    if (!created.has_value()) {
        FAIL() << "the live event refused the setup";
    }
    auto live = std::make_unique<LiveEvent>(*created);
    EXPECT_EQ(live->turn(), LiveEvent::Turn::kRivals) << "the rivals choose their gears first";
    EXPECT_LE(live->advance(1), 1);
    while (live->turn() == LiveEvent::Turn::kRivals) {
        live->advance(kSlice);
    }
    ASSERT_EQ(live->turn(), LiveEvent::Turn::kPlayerPull);
    EXPECT_EQ(live->advance(kSlice), 0);
    EXPECT_EQ(live->turn(), LiveEvent::Turn::kPlayerPull);
    const std::optional<event::Pull> pull = live->pending_pull();
    ASSERT_TRUE(pull.has_value());
    EXPECT_EQ(pull->puller, player);
    EXPECT_EQ(pull->kind, event::PullKind::kTest);
    EXPECT_EQ(live->pull_rules().track_length_m, s.rules.max_distance_m);
    EXPECT_EQ(live->pull_rules().full_pull_line_m, s.rules.full_pull_m);
    EXPECT_EQ(live->sled().knives.count, s.venue.sled.knives.count);
    // The player's tractor was tried too: the operator knows what to expect.
    EXPECT_GT(live->expected_m(player), 0.0);

    // A short test pull: the operator lightens the sled, and the rivals go on.
    const event::Outcome outcome =
        live->record_player({.ending = run::Ending::kStalled, .distance_m = 80.0}, 5);
    EXPECT_EQ(outcome.change, event::SledChange::kLighter);
    EXPECT_EQ(live->turn(), LiveEvent::Turn::kRivals);
    EXPECT_EQ(live->log().back().pull.puller, player);
    EXPECT_EQ(live->log().back().gear, 5);
}

// The player's crew names a gear before their pulls: the one their own
// tractor went furthest in at the event's gear trials, as best_gear_trial
// finds it on the event's sled, whatever the field's guess for them
// (gear()) makes of it.
TEST(LiveEvent, ThePlayersCrewNamesTheGearTheirTrialsLiked) {
    const EventSetup s = shipped();
    for (const int player : {s.order[0], s.order[2], s.order[kPullers - 1]}) {
        std::optional<LiveEvent> created =
            LiveEvent::create(s.rules, s.venue, s.field, s.variation, s.pull_to_pull,
                              s.running_order(), player, kSeed);
        if (!created.has_value()) {
            FAIL() << "the live event refused the setup";
        }
        auto live = std::make_unique<LiveEvent>(*created);
        EXPECT_EQ(live->player_best_gear(), 0) << "before the trials";
        while (live->turn() == LiveEvent::Turn::kRivals) {
            live->advance(kSlice);
        }
        const std::optional<GearTrial> trial =
            best_gear_trial(s.field.pullers.at(static_cast<std::size_t>(player)), s.venue.sled,
                            live->venue().track, s.variation.lowest_gear, s.variation.highest_gear,
                            trial_pull_rules(s.rules, s.venue, s.rules.full_pull_m));
        if (!trial) {
            FAIL() << "the trial was refused";
        }
        EXPECT_EQ(live->player_best_gear(), trial->gear) << player;
    }
}

// The player stopped short of the restart line and moves back: the move is
// logged, the rivals pull on, and the player is due again
// event::kDeferPlaces pulls later (or last).
TEST(LiveEvent, ThePlayerMayMoveBack) {
    const EventSetup s = shipped();
    const int player = s.order[0];
    std::optional<LiveEvent> created = LiveEvent::create(
        s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), player, kSeed);
    if (!created.has_value()) {
        FAIL() << "the live event refused the setup";
    }
    auto live = std::make_unique<LiveEvent>(*created);
    while (live->turn() == LiveEvent::Turn::kRivals) {
        live->advance(kSlice);
    }
    ASSERT_EQ(live->turn(), LiveEvent::Turn::kPlayerPull);
    // The first to pull, at most to the end of the order.
    const int places = std::min(event::kDeferPlaces, live->puller_count() - 1);
    EXPECT_EQ(live->defer_player(), places);
    EXPECT_EQ(live->log().back().pull.puller, player);
    EXPECT_EQ(live->log().back().moved_back, places);
    EXPECT_EQ(live->turn(), LiveEvent::Turn::kRivals);
    const std::size_t moved_at = live->log().size();
    while (live->turn() == LiveEvent::Turn::kRivals) {
        live->advance(kSlice);
    }
    ASSERT_EQ(live->turn(), LiveEvent::Turn::kPlayerPull);
    int pulls_since = 0;
    for (std::size_t i = moved_at; i < live->log().size(); ++i) {
        pulls_since += live->log()[i].deciding < 0 ? 1 : 0;
    }
    EXPECT_EQ(pulls_since, places);
}

// The player leaves the event before hooking on: the leaving is logged,
// the rivals pull the event to its end without them, and they stand last,
// a DNS.
TEST(LiveEvent, ThePlayerMayLeaveTheEvent) {
    const EventSetup s = shipped();
    const int player = s.order[0];
    std::optional<LiveEvent> created = LiveEvent::create(
        s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), player, kSeed);
    if (!created.has_value()) {
        FAIL() << "the live event refused the setup";
    }
    auto live = std::make_unique<LiveEvent>(*created);
    EXPECT_FALSE(live->withdraw_player(false)) << "the rivals are choosing their gears";
    while (live->turn() == LiveEvent::Turn::kRivals) {
        live->advance(kSlice);
    }
    ASSERT_EQ(live->turn(), LiveEvent::Turn::kPlayerPull);
    EXPECT_FALSE(live->player_started());
    const std::size_t logged = live->log().size();
    EXPECT_TRUE(live->withdraw_player(false));
    ASSERT_EQ(live->log().size(), logged + 1);
    EXPECT_TRUE(live->log().back().withdrew);
    EXPECT_EQ(live->log().back().pull.puller, player);
    for (int guard = 0; guard < 100'000 && live->turn() == LiveEvent::Turn::kRivals; ++guard) {
        live->advance(kSlice);
    }
    ASSERT_EQ(live->turn(), LiveEvent::Turn::kFinished);
    for (std::size_t i = logged + 1; i < live->log().size(); ++i) {
        const LogEntry& entry = live->log()[i];
        EXPECT_TRUE(entry.deciding >= 0 || entry.pull.puller != player) << "no more pulls";
    }
    const event::Standing& last = live->standings().back();
    EXPECT_EQ(last.puller, player);
    EXPECT_TRUE(last.did_not_start);
}

// Leaving mid-pull hooked on wears the engine as far as the pull ran, a
// breakage in it too, as a recorded pull would; leaving after the pull was
// recorded keeps it.
TEST(LiveEvent, LeavingMidPullWearsTheEngine) {
    EventSetup s = shipped();
    const int player = s.order[0];
    // An engine that wears (the club's farm engines do not).
    s.field.pullers.at(static_cast<std::size_t>(player)).tractor.engine.durability =
        engine::Durability{.wear_per_full_load_s = 0.001,
                           .rev_limit_rad_s = 1.0e3,
                           .wear_per_rev_share_s = 0.0,
                           .boost_limit_pa = 5.0e5,
                           .wear_per_bar_s = 0.0,
                           .heat_limit_k = 333.15,
                           .wear_per_k_s = 0.0,
                           .break_per_wear = 1.0};
    const auto due = [&]() {
        std::optional<LiveEvent> created =
            LiveEvent::create(s.rules, s.venue, s.field, s.variation, s.pull_to_pull,
                              s.running_order(), player, kSeed);
        if (!created.has_value()) {
            throw std::runtime_error("the live event refused the setup");
        }
        auto live = std::make_unique<LiveEvent>(*created);
        while (live->turn() == LiveEvent::Turn::kRivals) {
            live->advance(kSlice);
        }
        return live;
    };
    const auto broken = due();
    ASSERT_TRUE(
        broken->withdraw_player(true, run::Result{.breakage = engine::Breakage::kBearings}));
    EXPECT_EQ(broken->log().back().breakage, engine::Breakage::kBearings);
    EXPECT_EQ(broken->wear().at(static_cast<std::size_t>(player)), 0.0) << "to be rebuilt";
    EXPECT_FALSE(broken->standings().back().did_not_start);

    const auto worn = due();
    const double before = worn->wear().at(static_cast<std::size_t>(player));
    ASSERT_TRUE(worn->withdraw_player(true, run::Result{.stress = {.full_load_s = 10.0}}));
    EXPECT_NEAR(worn->wear().at(static_cast<std::size_t>(player)), before + 0.01, 1e-12);
}

// The player's Exit after their pull has ended (LiveEvent::leave_player):
// with nothing left to give up the pull counts and they keep its place; a
// test pull whose decision is still to come is given up, last; and a pull
// annulled by a move back stays annulled.
TEST(LiveEvent, LeavingAfterAnEndedPull) {
    const EventSetup s = shipped();
    const auto due = [&](int player) {
        std::optional<LiveEvent> created =
            LiveEvent::create(s.rules, s.venue, s.field, s.variation, s.pull_to_pull,
                              s.running_order(), player, kSeed);
        if (!created.has_value()) {
            throw std::runtime_error("the live event refused the setup");
        }
        auto live = std::make_unique<LiveEvent>(*created);
        while (live->turn() == LiveEvent::Turn::kRivals) {
            live->advance(kSlice);
        }
        return live;
    };
    const auto line_of = [](LiveEvent& live, int puller) {
        for (const event::Standing& line : live.standings()) {
            if (line.puller == puller) {
                return line;
            }
        }
        throw std::runtime_error("not in the standings");
    };
    const auto finish = [](LiveEvent& live) {
        for (int guard = 0; guard < 100'000 && live.turn() == LiveEvent::Turn::kRivals; ++guard) {
            live.advance(kSlice);
        }
    };

    // The last in the order pulls a competition pull, far short of the
    // pull-off: nothing left to give up.
    const int last = s.order[kPullers - 1];
    const auto short_pull = due(last);
    ASSERT_EQ(short_pull->pending_pull().value_or(event::Pull{}).kind,
              event::PullKind::kCompetition);
    EXPECT_EQ(short_pull->leave_player(
                  {.ended = run::Result{.ending = run::Ending::kStalled, .distance_m = 20.0},
                   .gear = 5,
                   .hooked_on = true,
                   .so_far = std::nullopt}),
              LiveEvent::Left::kRecorded);
    finish(*short_pull);
    ASSERT_EQ(short_pull->turn(), LiveEvent::Turn::kFinished);
    EXPECT_FALSE(line_of(*short_pull, last).withdrawn) << "the pull's place stands";
    EXPECT_EQ(line_of(*short_pull, last).distance_m, 20.0);

    // The first in the order tests the sled: their keep-or-re-pull is still
    // to come, so they give it up.
    const int first = s.order[0];
    const auto test_pull = due(first);
    EXPECT_EQ(test_pull->leave_player(
                  {.ended = run::Result{.ending = run::Ending::kStalled, .distance_m = 95.0},
                   .gear = 5,
                   .hooked_on = true,
                   .so_far = std::nullopt}),
              LiveEvent::Left::kWithdrawn);
    finish(*test_pull);
    EXPECT_TRUE(line_of(*test_pull, first).withdrawn);
    EXPECT_EQ(line_of(*test_pull, first).place, kPullers);

    // Out of bounds before the restart line, moved back: annulled, so a DNF
    // (the last place's points), not a disqualification.
    const auto moved = due(first);
    EXPECT_EQ(moved->leave_player({.ended = run::Result{.ending = run::Ending::kOutOfBounds},
                                   .gear = 5,
                                   .moved_back = true,
                                   .hooked_on = true,
                                   .so_far = std::nullopt}),
              LiveEvent::Left::kWithdrawn);
    finish(*moved);
    const event::Standing left = line_of(*moved, first);
    EXPECT_TRUE(left.withdrawn);
    EXPECT_FALSE(left.disqualified);
    EXPECT_FALSE(left.did_not_start);
    EXPECT_EQ(moved->leave_player(LiveEvent::Leaving{}), LiveEvent::Left::kNothing) << "once";
}

TEST(LiveEvent, RefusesWhatPlayEventWould) {
    const EventSetup s = shipped();
    EXPECT_FALSE(LiveEvent::create(s.rules, s.venue, s.field, s.variation, s.pull_to_pull,
                                   s.running_order(), kPullers, kSeed));
    EXPECT_FALSE(LiveEvent::create(s.rules, s.venue, s.field, s.variation, s.pull_to_pull,
                                   s.running_order(), -1, kSeed));
    EXPECT_FALSE(LiveEvent::create(s.rules, s.venue, s.field, s.variation, s.pull_to_pull,
                                   s.running_order().first(kPullers - 1), 0, kSeed));
}

// Each event lays the track's spots from its own seed (another season's
// event, other spots), and a crew sees them roughest when its puller pulls
// first: with every pull before its own it knows more, the player's crew
// as the rivals'.
TEST(LiveEvent, EachEventHasItsOwnSpotsAndEarlyCrewsKnowLess) {
    const EventSetup s = shipped("dry_hard_clay.toml");
    // The crew's report when `player` is first due to pull.
    const auto report_when_due = [&](int player, std::uint64_t seed) -> crew::Report {
        std::optional<LiveEvent> created =
            LiveEvent::create(s.rules, s.venue, s.field, s.variation, s.pull_to_pull,
                              s.running_order(), player, seed);
        if (!created) {
            ADD_FAILURE() << "the live event refused the setup";
            return {};
        }
        auto live = std::make_unique<LiveEvent>(*created);
        for (int guard = 0; guard < 100'000 && live->turn() == LiveEvent::Turn::kRivals; ++guard) {
            live->advance(kSlice);
        }
        EXPECT_EQ(live->turn(), LiveEvent::Turn::kPlayerPull);
        return live->player_crew_report();
    };
    const crew::Report first = report_when_due(s.order[0], kSeed);
    const crew::Report last = report_when_due(s.order[kPullers - 1], kSeed);
    EXPECT_DOUBLE_EQ(first.uncertainty, 1.0);
    EXPECT_LT(last.uncertainty, 0.5);
    EXPECT_GT(last.count, first.count);

    const auto spots_seed = [&](std::uint64_t seed) {
        std::optional<LiveEvent> created = LiveEvent::create(
            s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), 0, seed);
        const auto live = created ? std::make_unique<LiveEvent>(*created) : nullptr;
        return live && live->venue().track.hard_spots ? live->venue().track.hard_spots->seed : 0U;
    };
    EXPECT_EQ(spots_seed(kSeed), spots_seed(kSeed));
    EXPECT_NE(spots_seed(kSeed), spots_seed(kSeed + 1));
    EXPECT_NE(spots_seed(kSeed), s.venue.track.hard_spots.value_or(track::HardSpots{}).seed);
}

}  // namespace
}  // namespace tp::field
