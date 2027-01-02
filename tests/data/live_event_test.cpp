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
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

namespace tp::field {
namespace {

// Few pullers and, where the gears picked do not matter, one gear to try, so
// the debug build plays the events quickly.
constexpr int kPullers = 6;
constexpr int kOnlyGear = 5;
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
// `track_file` (in data/tracks), the pullers picking from `gears` (the
// event's own, or only kOnlyGear); throws if it cannot load.
enum class Gears : std::uint8_t { kOne, kTheEvents };
EventSetup shipped(const char* track_file = nullptr, Gears gears = Gears::kOne) {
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
    if (gears == Gears::kOne) {
        variation.lowest_gear = kOnlyGear;
        variation.highest_gear = kOnlyGear;
    }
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
// each of their pulls and decisions from `played`'s log, in turn; or leaving
// the event in the middle of their first pull-off (`leaves`).
std::unique_ptr<LiveEvent> replay(const EventSetup& s, const PlayedEvent& played, int player,
                                  bool leaves = false) {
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
                if (leaves && pull->kind == event::PullKind::kPullOff) {
                    EXPECT_TRUE(live->withdraw_player(true, result));
                } else {
                    live->record_player(result, line->gear);
                }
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

// The pull-offs of `played` on a sled heavier than the first pull's, where
// the pullers pick their gear again, in turn.
std::vector<LogEntry> heavier_pull_offs(const PlayedEvent& played) {
    std::vector<LogEntry> out;
    for (std::size_t i = 0; i < played.log_size; ++i) {
        const LogEntry& e = played.log[i];
        if (e.deciding < 0 && e.pull.kind == event::PullKind::kPullOff &&
            e.knives > played.log[0].knives) {
            out.push_back(e);
        }
    }
    return out;
}

// With the player pulling what the scripted puller pulled, the live event
// is play_event's, line for line: the rivals' gears, every pull (each from
// where its crew put the sled), the operator's verdicts, the decisions and
// the standings. So the game's event is the tools' event, whoever the
// player is: on one with hard and weak spots and on the even club track.
// The pull-offs on a sled made heavier are pulled in the gears the rivals
// pick again for it (gears_again), the player's guess drawn and unused.
TEST(LiveEvent, IsPlayEventWithThePlayerPullingAsScripted) {
    struct Case {
        const char* track_file;
        std::vector<int> players;
    };
    for (const Case& c : {Case{.track_file = "dry_hard_clay.toml", .players = {0, 1, 2, 3, 4, 5}},
                          Case{.track_file = nullptr, .players = {0, 3}}}) {
        SCOPED_TRACE(c.track_file == nullptr ? "the club track" : c.track_file);
        const EventSetup s = shipped(c.track_file, Gears::kTheEvents);
        ASSERT_LT(s.variation.lowest_gear, s.variation.highest_gear) << "a gear to guess";
        const std::optional<PlayedEvent> scripted = play_event(
            s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), kSeed);
        if (!scripted.has_value()) {
            FAIL() << "play_event refused the setup";
        }
        const auto played = std::make_unique<PlayedEvent>(*scripted);
        if (c.track_file != nullptr) {
            EXPECT_GE(heavier_pull_offs(*played).size(), 2U)
                << "the event reaches a heavier pull-off, a rival's after the player's";
        }
        for (const int player : c.players) {
            expect_live_is_played(s, *played, player);
        }
    }
}

// A player who leaves in the middle of a pull-off has taken the pull's draws:
// the rivals after them in that round pull in the gears they would have.
TEST(LiveEvent, LeavingAPullOffLeavesTheRivalsTheirGears) {
    const EventSetup s = shipped("dry_hard_clay.toml", Gears::kTheEvents);
    const std::optional<PlayedEvent> scripted = play_event(
        s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), kSeed);
    if (!scripted.has_value()) {
        FAIL() << "play_event refused the setup";
    }
    const auto played = std::make_unique<PlayedEvent>(*scripted);
    const std::vector<LogEntry> pull_offs = heavier_pull_offs(*played);
    ASSERT_GE(pull_offs.size(), 2U);
    const std::unique_ptr<LiveEvent> live = replay(s, *played, pull_offs[0].pull.puller, true);
    ASSERT_NE(live, nullptr);
    EXPECT_EQ(live->turn(), LiveEvent::Turn::kFinished);
    std::size_t rivals = 0;
    for (const LogEntry& line : live->log()) {
        for (const LogEntry& before : std::span{pull_offs}.subspan(1)) {
            if (line.deciding < 0 && line.pull.puller == before.pull.puller &&
                line.pull.kind == before.pull.kind &&
                line.pull.pull_off_round == before.pull.pull_off_round &&
                before.pull.pull_off_round == pull_offs[0].pull.pull_off_round) {
                EXPECT_EQ(line.gear, before.gear) << line.pull.puller;
                ++rivals;
            }
        }
    }
    EXPECT_GE(rivals, 1U);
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

std::unique_ptr<LiveEvent> live_event(const EventSetup& s, int player) {
    std::optional<LiveEvent> created = LiveEvent::create(
        s.rules, s.venue, s.field, s.variation, s.pull_to_pull, s.running_order(), player, kSeed);
    if (!created.has_value()) {
        throw std::runtime_error("the live event refused the setup");
    }
    return std::make_unique<LiveEvent>(*created);
}

// What a player does at an event, one thing after another: their first pull
// moved back, then pulls to the line and a re-pull, and with `leaves` they
// leave in the first pull-off, partway through the pull.
void play_on(LiveEvent& live, bool leaves, std::int64_t slice) {
    switch (live.turn()) {
        case LiveEvent::Turn::kRivals:
            live.advance(slice);
            break;
        case LiveEvent::Turn::kPlayerPull:
            if (!live.player_started() && live.may_defer_player() &&
                std::ranges::none_of(live.log(), [](const LogEntry& e) { return e.moved_back; })) {
                live.defer_player();
            } else if (leaves && live.pending_pull().value_or(event::Pull{}).kind ==
                                     event::PullKind::kPullOff) {
                live.withdraw_player(true, run::Result{.stress = {.full_load_s = 7.0}});
            } else {
                live.record_player({.ending = run::Ending::kFullPull,
                                    .distance_m = live.full_pull_m() + 1.0,
                                    .stress = {.full_load_s = 9.0}},
                                   6);
            }
            break;
        case LiveEvent::Turn::kPlayerDecision:
            live.decide_player(false);
            break;
        case LiveEvent::Turn::kFinished:
        case LiveEvent::Turn::kFailed:
            break;
    }
}

// An event left halfway, wherever it was left, goes on from its trials and
// log as if it never stopped: in the rivals' gear trials, in a rival's pull
// (which starts over), before the player's pull or decision, and finished;
// every pull after it, the wear and the standings bit for bit the same.
TEST(LiveEvent, IsRestoredWhereverItWasLeft) {
    EventSetup s = shipped();
    // Engines that wear and may break, so their draws and wear count too.
    for (Puller& puller : s.field.pullers) {
        puller.tractor.engine.durability = engine::Durability{.wear_per_full_load_s = 0.02,
                                                              .rev_limit_rad_s = 1.0e3,
                                                              .wear_per_rev_share_s = 0.0,
                                                              .boost_limit_pa = 5.0e5,
                                                              .wear_per_bar_s = 0.0,
                                                              .heat_limit_k = 333.15,
                                                              .wear_per_k_s = 0.0,
                                                              .break_per_wear = 0.3};
    }
    const int player = s.order[1];
    for (const bool leaves : {false, true}) {
        SCOPED_TRACE(leaves ? "leaving in the pull-off" : "to the end");
        const auto live = live_event(s, player);
        std::vector<std::unique_ptr<LiveEvent>> left;
        std::size_t lines = 0;
        std::size_t trials = 0;
        const auto restored = [&]() {
            auto again = live_event(s, player);
            EXPECT_TRUE(live->restorable());
            EXPECT_TRUE(again->restore(live->trials(), live->log()));
            EXPECT_EQ(again->turn(), live->turn());
            EXPECT_EQ(log_hash(again->log()), log_hash(live->log()));
            EXPECT_EQ(again->wear(), live->wear());
            return again;
        };
        bool moved_back = false;
        bool left_event = false;
        for (int guard = 0; guard < 100'000 && live->turn() != LiveEvent::Turn::kFinished;
             ++guard) {
            ASSERT_NE(live->turn(), LiveEvent::Turn::kFailed);
            play_on(*live, leaves, kSlice);
            // At every line of the log and some way into the gear trials.
            if (live->log().size() != lines || live->trials().size() > trials + 9) {
                lines = live->log().size();
                trials = live->trials().size();
                left.push_back(restored());
            }
        }
        for (const LogEntry& e : live->log()) {
            moved_back = moved_back || e.moved_back != 0;
            left_event = left_event || e.withdrew;
        }
        EXPECT_TRUE(moved_back);
        EXPECT_EQ(left_event, leaves);
        ASSERT_GT(left.size(), 8U);
        // Played on, two of them come to the same end: left in the gear
        // trials, and in the middle of the event.
        for (const std::size_t i : {std::size_t{1}, left.size() / 2}) {
            SCOPED_TRACE(i);
            LiveEvent& again = *left[i];
            for (int guard = 0; guard < 100'000 && again.turn() != LiveEvent::Turn::kFinished;
                 ++guard) {
                play_on(again, leaves, 4 * kSlice);
            }
            EXPECT_EQ(log_hash(again.log()), log_hash(live->log()));
            EXPECT_EQ(again.wear(), live->wear());
            const auto a = again.standings();
            const auto b = live->standings();
            ASSERT_EQ(a.size(), b.size());
            for (std::size_t p = 0; p < a.size(); ++p) {
                EXPECT_EQ(a[p].puller, b[p].puller) << p;
                EXPECT_EQ(a[p].withdrawn, b[p].withdrawn) << p;
            }
        }
    }
}

// What does not fit the event is refused: a line missing or another
// puller's, trials missing or too many, or an event already under way.
TEST(LiveEvent, RefusesToRestoreWhatDoesNotFit) {
    const EventSetup s = shipped();
    const int player = s.order[2];
    const auto live = live_event(s, player);
    while (live->turn() == LiveEvent::Turn::kRivals) {
        live->advance(kSlice);
    }
    const auto log = live->log();
    const auto trials = live->trials();
    ASSERT_GE(log.size(), 2U);
    EXPECT_FALSE(live_event(s, player)->restore(trials, log.subspan(1)));
    EXPECT_FALSE(live_event(s, player)->restore(trials.first(trials.size() / 2), log));
    std::vector<double> more{trials.begin(), trials.end()};
    more.push_back(50.0);
    EXPECT_FALSE(live_event(s, player)->restore(more, log));
    std::vector<LogEntry> swapped{log.begin(), log.end()};
    swapped.front().pull.puller = player;
    EXPECT_FALSE(live_event(s, player)->restore(trials, swapped));
    // What no pull comes to: from a save that was damaged or edited.
    for (const double wear : {-0.1, 1.0, std::numeric_limits<double>::quiet_NaN()}) {
        std::vector<LogEntry> worn{log.begin(), log.end()};
        worn.front().wear_after = wear;
        EXPECT_FALSE(live_event(s, player)->restore(trials, worn)) << wear;
    }
    for (const double reached_m : {-1.0, std::numeric_limits<double>::infinity()}) {
        std::vector<LogEntry> pulled{log.begin(), log.end()};
        pulled.front().reached_m = reached_m;
        EXPECT_FALSE(live_event(s, player)->restore(trials, pulled)) << reached_m;
        std::vector<double> tried{trials.begin(), trials.end()};
        tried.front() = reached_m;
        EXPECT_FALSE(live_event(s, player)->restore(tried, log)) << reached_m;
    }
    EXPECT_FALSE(live->restore(trials, log)) << "under way";
    EXPECT_TRUE(live_event(s, player)->restore({}, {})) << "nothing yet: from the beginning";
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
