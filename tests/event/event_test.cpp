#include "tp/core/event/event.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <limits>
#include <optional>
#include <set>
#include <span>
#include <vector>

#include "../sled/reference_sled.hpp"

namespace tp::event {
namespace {

// The NTTO's rules for a standard class, and a 5 m rule of thumb.
constexpr Rules kRules{.full_pull_m = 100.0,
                       .extended_lines_m = {110.0},
                       .extended_line_count = 1,
                       .max_distance_m = 130.0,
                       .pull_off_full_pull_m = 120.0,
                       .pull_off_places = 4,
                       .qualifying_below_line_m = 10.0,
                       .decide_after_pulls = 2,
                       .repull_after_pulls = 5,
                       .sled_target_m = 90.0,
                       .step_m = 5.0,
                       .max_steps_per_change = 4,
                       .first_pull_off_max_steps = 8,
                       .trouble_share = std::nullopt};

std::vector<int> in_order(int count) {
    std::vector<int> order(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        order[static_cast<std::size_t>(i)] = i;
    }
    return order;
}

Event make(int count, const sled::Params& sled = sled::testing::reference_params(),
           const Rules& rules = kRules) {
    const std::vector<int> order = in_order(count);
    const auto event = Event::create(rules, sled, order);
    if (!event) {
        std::abort();
    }
    return *event;
}

Pull next_of(const Event& event) {
    const std::optional<Pull> pull = event.next();
    if (!pull) {
        std::abort();
    }
    return *pull;
}

// Runs the event to its end: each pull reaches what `reach` says, and test
// pullers decide with `keep` (the suggested choice by default). Returns the
// pulls made, in order.
std::vector<Pull> run(Event& event, const std::function<double(const Pull&)>& reach,
                      const std::function<bool(const Event&)>& keep = {}) {
    std::vector<Pull> pulls;
    while (!event.finished()) {
        if (event.decision_due()) {
            event.decide(keep ? keep(event) : event.suggested_keep());
            continue;
        }
        const Pull pull = next_of(event);
        pulls.push_back(pull);
        event.record(reach(pull));
    }
    return pulls;
}

int knives(const Event& event) {
    return event.sled().knives.count;
}

TEST(EventRules, RejectsNonsense) {
    EXPECT_EQ(validate(kRules), std::nullopt);
    const auto with = [](auto mutate) {
        Rules r = kRules;
        mutate(r);
        return validate(r);
    };
    EXPECT_EQ(with([](Rules& r) { r.step_m = std::numeric_limits<double>::quiet_NaN(); }),
              ParamError::kNotFinite);
    EXPECT_EQ(with([](Rules& r) { r.extended_lines_m[0] = 95.0; }),
              ParamError::kDistancesOutOfOrder);
    EXPECT_EQ(with([](Rules& r) {
                  r.extended_lines_m = {110.0, 110.0};
                  r.extended_line_count = 2;
              }),
              ParamError::kDistancesOutOfOrder)
        << "each line further than the one before";
    EXPECT_EQ(with([](Rules& r) {
                  r.extended_lines_m = {110.0, 135.0};
                  r.extended_line_count = 2;
              }),
              ParamError::kDistancesOutOfOrder)
        << "no line past the maximum distance";
    EXPECT_EQ(with([](Rules& r) { r.extended_line_count = kMaxExtendedLines + 1; }),
              ParamError::kDistancesOutOfOrder);
    EXPECT_EQ(with([](Rules& r) { r.max_distance_m = 105.0; }), ParamError::kDistancesOutOfOrder);
    EXPECT_EQ(with([](Rules& r) { r.qualifying_below_line_m = 120.0; }),
              ParamError::kDistancesOutOfOrder);
    EXPECT_EQ(with([](Rules& r) { r.pull_off_full_pull_m = 95.0; }),
              ParamError::kDistancesOutOfOrder);
    EXPECT_EQ(with([](Rules& r) { r.pull_off_full_pull_m = 140.0; }),
              ParamError::kDistancesOutOfOrder);
    EXPECT_EQ(with([](Rules& r) { r.pull_off_places = 0; }), ParamError::kPlacesOutOfRange);
    EXPECT_EQ(with([](Rules& r) { r.repull_after_pulls = 2; }), ParamError::kTurnsOutOfOrder);
    EXPECT_EQ(with([](Rules& r) { r.step_m = 0.0; }), ParamError::kStepNotPositive);
    EXPECT_EQ(with([](Rules& r) { r.max_steps_per_change = 0; }), ParamError::kMaxStepsNotPositive);
    EXPECT_EQ(with([](Rules& r) { r.first_pull_off_max_steps = 0; }),
              ParamError::kFirstPullOffMaxStepsNotPositive);
    EXPECT_EQ(with([](Rules& r) { r.trouble_share = 1.0; }),
              ParamError::kOperatorJudgementOutOfRange);
    EXPECT_EQ(with([](Rules& r) { r.trouble_share = std::nan(""); }),
              ParamError::kOperatorJudgementOutOfRange);
}

TEST(Event, RejectsABadRunningOrder) {
    const sled::Params sled = sled::testing::reference_params();
    const std::array<int, 3> twice = {0, 1, 1};
    const std::array<int, 2> outside = {0, 2};
    EXPECT_FALSE(Event::create(kRules, sled, twice).has_value());
    EXPECT_FALSE(Event::create(kRules, sled, outside).has_value());
    EXPECT_FALSE(Event::create(kRules, sled, std::span<const int>{}).has_value());
}

// The draw is a permutation of the field, the same for the same seed.
TEST(Event, RunningOrderIsADeterministicDraw) {
    const auto order = running_order(15, 42);
    std::array<int, 15> sorted{};
    std::copy_n(order.begin(), 15, sorted.begin());
    std::ranges::sort(sorted);
    for (int i = 0; i < 15; ++i) {
        EXPECT_EQ(sorted[static_cast<std::size_t>(i)], i);
    }
    EXPECT_EQ(running_order(15, 42), order);
    EXPECT_NE(running_order(15, 43), order);
}

// Guests pull last in their class: the competitors are drawn among
// themselves, then the guests after them, in a drawn order too.
TEST(Event, GuestsPullLastInTheRunningOrder) {
    constexpr int kCount = 14;
    constexpr int kGuests = 2;
    std::set<std::vector<int>> guest_orders;
    for (std::uint64_t seed = 0; seed < 50; ++seed) {
        const auto order = running_order(kCount, seed, kGuests);
        for (int i = 0; i < kCount; ++i) {
            EXPECT_EQ(order[static_cast<std::size_t>(i)] >= kCount - kGuests, i >= kCount - kGuests)
                << "seed " << seed << ", place " << i;
        }
        guest_orders.insert({order[kCount - 2], order[kCount - 1]});
        const std::span<const int> drawn{order.data(), static_cast<std::size_t>(kCount)};
        EXPECT_TRUE(Event::create(kRules, sled::testing::reference_params(), drawn, kGuests));
    }
    EXPECT_EQ(guest_orders.size(), 2U) << "both guests' orders are drawn";
    // Without guests, the draw is the whole field's, as it always was.
    EXPECT_EQ(running_order(kCount, 42, 0), running_order(kCount, 42));
}

// A running order with a guest before a competitor is refused.
TEST(Event, RejectsAGuestBeforeACompetitor) {
    const sled::Params sled = sled::testing::reference_params();
    EXPECT_FALSE(Event::create(kRules, sled, std::vector<int>{0, 2, 1}, 1).has_value());
    EXPECT_TRUE(Event::create(kRules, sled, std::vector<int>{1, 0, 2}, 1).has_value());
}

// The first puller tests the sled. A test pull the operator is happy with
// changes nothing; the test puller decides after the third pull, and a kept
// test pull is their result.
TEST(Event, FirstPullIsATestPull) {
    Event event = make(6);
    EXPECT_EQ(next_of(event).kind, PullKind::kTest);
    const Outcome outcome = event.record(95.0);
    EXPECT_EQ(outcome.change, SledChange::kNone);
    EXPECT_EQ(next_of(event).kind, PullKind::kCompetition);
    event.record(80.0);
    EXPECT_FALSE(event.decision_due());
    event.record(85.0);
    ASSERT_EQ(event.decision_due(), 0);
    EXPECT_FALSE(event.next().has_value()) << "waits for the decision";
    EXPECT_TRUE(event.suggested_keep()) << "95 m beats everyone since";
    event.decide(true);
    EXPECT_EQ(event.standings()[0].puller, 0);
    EXPECT_EQ(event.standings()[0].distance_m, 95.0);
}

// A puller who stopped short of the restart line pulls again a few places
// later; as the test puller, they hand the test to the next puller.
TEST(Event, ADeferredPullerPullsLater) {
    Event event = make(10);
    EXPECT_EQ(event.defer(kDeferPlaces), kDeferPlaces);
    EXPECT_EQ(next_of(event).puller, 1);
    EXPECT_EQ(next_of(event).kind, PullKind::kTest) << "the next puller tests the sled";
    for (int puller = 1; puller <= kDeferPlaces; ++puller) {
        ASSERT_EQ(next_of(event).puller, puller);
        event.record(95.0);
        if (const std::optional<int> due = event.decision_due()) {
            event.decide(true);
        }
    }
    EXPECT_EQ(next_of(event).puller, 0);
    EXPECT_EQ(next_of(event).kind, PullKind::kCompetition);
    // At the end of the order there is nowhere further back to go.
    Event last = make(2);
    last.record(80.0);
    EXPECT_EQ(last.defer(kDeferPlaces), 0);
    EXPECT_EQ(next_of(last).puller, 1);
}

// A disqualified test pull says nothing about the sled and does not count:
// the sled stays, the next puller tests it, and the test puller pulls again
// where a re-pull goes, without a decision.
TEST(Event, DisqualifiedTestPullLeavesTheSled) {
    Event event = make(6);
    const int before = knives(event);
    ASSERT_EQ(next_of(event).kind, PullKind::kTest);
    const Outcome outcome = event.record_disqualified();
    EXPECT_EQ(outcome.change, SledChange::kNone);
    EXPECT_EQ(knives(event), before);
    const Pull second = next_of(event);
    EXPECT_EQ(second.puller, 1);
    EXPECT_EQ(second.kind, PullKind::kTest);
    // 70 m makes the sled lighter, unaffected by the disqualified pull.
    EXPECT_EQ(event.record(70.0).change, SledChange::kLighter);
    // The re-pull comes where a re-pull goes: the pull after the test pull's
    // repull_after_pulls (the 7th of the event), as a re-pull, not a test,
    // and puller 0 never has a keep-or-re-pull decision.
    int pull_number = 2;
    int pulled_again_at = 0;
    while (!event.finished()) {
        if (const std::optional<int> due = event.decision_due()) {
            EXPECT_NE(*due, 0);
            event.decide(event.suggested_keep());
            continue;
        }
        const Pull pull = next_of(event);
        ++pull_number;
        if (pull.puller == 0 && pull.kind != PullKind::kPullOff) {
            EXPECT_EQ(pull.kind, PullKind::kRepull);
            pulled_again_at = pull_number;
        }
        event.record(pull.puller == 0 ? 90.0 : 95.0);
    }
    EXPECT_EQ(pulled_again_at, 1 + kRules.repull_after_pulls + 1);
    const std::span<const Standing> standings = event.standings();
    const Standing& last = standings.back();
    EXPECT_EQ(last.puller, 0);
    EXPECT_FALSE(last.disqualified);
    EXPECT_EQ(last.distance_m, 90.0);
}

// A disqualified pull counts 0 m and ranks behind every pull that counts,
// even one that went nowhere.
TEST(Event, DisqualifiedPullRanksLast) {
    Event event = make(4);
    std::vector<Pull> pulls;
    while (!event.finished()) {
        if (event.decision_due()) {
            event.decide(event.suggested_keep());
            continue;
        }
        const Pull pull = next_of(event);
        pulls.push_back(pull);
        if (pull.puller == 2 && pull.kind != PullKind::kPullOff) {
            event.record_disqualified();
        } else {
            event.record(pull.puller == 1 ? 0.0 : 95.0);
        }
    }
    const std::span<const Standing> standings = event.standings();
    ASSERT_EQ(standings.size(), 4U);
    EXPECT_EQ(standings[2].puller, 1);
    EXPECT_FALSE(standings[2].disqualified);
    EXPECT_EQ(standings[3].puller, 2);
    EXPECT_TRUE(standings[3].disqualified);
    EXPECT_EQ(standings[3].place, 4);
}

// Later test pulls count for the decision too: a test pull beaten by the
// next test pullers is better re-pulled.
TEST(Event, TestPullBeatenByLaterTestPullsIsRepulled) {
    Event event = make(6);
    event.record(80.0);  // lighter: the next puller tests
    event.record(88.0);  // lighter again
    event.record(95.0);  // within the target: no change
    ASSERT_EQ(event.decision_due(), 0);
    EXPECT_FALSE(event.suggested_keep());
}

// The operator learns what a step is worth from what each change does:
// two steps lighter that bring the next test pull 20 m further are worth
// about 10 m each, so the next change is smaller.
TEST(Event, OperatorLearnsWhatAStepIsWorth) {
    Event event = make(8);
    EXPECT_EQ(event.step_estimate_m(), kRules.step_m);
    event.record(84.0);   // 2 steps lighter
    event.record(104.0);  // 20 m further: 10 m a step (and the line moves to 110 m)
    EXPECT_GT(event.step_estimate_m(), kRules.step_m);
    EXPECT_NEAR(event.step_estimate_m(), 0.5 * (kRules.step_m + 10.0), 1e-12);
}

// A change is never more than the rules allow, however far off the test
// pull, and the pull-off sled neither.
TEST(Event, ChangesAreCapped) {
    Event event = make(6);
    const Outcome outcome = event.record(130.0);
    EXPECT_EQ(outcome.change, SledChange::kHeavier);
    EXPECT_EQ(outcome.steps, kRules.max_steps_per_change);
}

// 104 m by an average tractor, the 90 m target 10 m short of 100 m: the
// line to 110 m, the class's only further line; the sled stays.
TEST(Event, TestPullJustPastTheLineExtendsIt) {
    Event event = make(6);
    const sled::Params before = event.sled();
    const Outcome outcome = event.record(104.0);
    EXPECT_EQ(outcome.change, SledChange::kLineExtended);
    EXPECT_EQ(event.full_pull_m(), 110.0);
    EXPECT_EQ(event.sled().knives.count, before.knives.count);
    EXPECT_EQ(next_of(event).kind, PullKind::kCompetition) << "no change, no new test";
}

// A class with the lines 110, 115 and 120 m past its 100 m line, and its
// field's average meant to stop 7 m short of the line (93 m on 100 m).
Rules with_three_lines() {
    Rules rules = kRules;
    rules.sled_target_m = 93.0;
    rules.extended_lines_m = {110.0, 115.0, 120.0};
    rules.extended_line_count = 3;
    return rules;
}

// Six pullers, the first expected `first_m`, the others `others_m`.
Event six_expected(const Rules& rules, double first_m, double others_m) {
    const std::vector<int> order = in_order(6);
    std::optional<Event> event = Event::create(rules, sled::testing::reference_params(), order);
    if (!event) {
        std::abort();
    }
    event->expect(0, first_m);
    for (int i = 1; i < 6; ++i) {
        event->expect(i, others_m);
    }
    return *event;
}

// The line follows the field, not the test pull alone: it goes where the
// field's average would stop as far short of it as the target is of
// 100 m, so that the best few reach it, however far the test pull went.
TEST(Event, TheLineGoesWhereTheBestFewReachIt) {
    const Rules rules = with_three_lines();
    const auto line_after = [&](double first_m, double others_m, double reached_m) {
        Event event = six_expected(rules, first_m, others_m);
        const Outcome outcome = event.record(reached_m);
        EXPECT_NE(outcome.change, SledChange::kHeavier) << reached_m;
        return event.full_pull_m();
    };
    // The first 5 m below the field's average (105 m expected): 99.7 m
    // says the average gets about 104.7 m.
    EXPECT_EQ(line_after(100.0, 106.0, 99.7), 110.0);
    // The average 95 m: the line stays; so it does for a top tractor's
    // 101 m with the average about 95 m.
    EXPECT_EQ(line_after(90.0, 96.0, 90.0), 100.0);
    EXPECT_EQ(line_after(107.0, 100.0, 101.0), 100.0);
    // The average 108 m: 115 m; 112 m: 120 m.
    EXPECT_EQ(line_after(100.0, 106.0, 103.0), 115.0);
    EXPECT_EQ(line_after(100.0, 106.0, 107.0), 120.0);
    // Halfway between 100 and 110 m less the 7 m: 98 m. Either side of it.
    EXPECT_EQ(line_after(97.0, 100.0, 96.0), 110.0) << "the average 98.5 m";
    EXPECT_EQ(line_after(97.0, 100.0, 95.0), 100.0) << "the average 97.5 m";
    // A test pull past 110 m with the average at 104 m: 110 m all the same.
    EXPECT_EQ(line_after(110.0, 102.8, 111.0), 110.0);
}

// A moved line leaves the sled; no new test pull.
TEST(Event, AMovedLineLeavesTheSled) {
    Event event = six_expected(with_three_lines(), 100.0, 106.0);
    const sled::Params before = event.sled();
    EXPECT_EQ(event.record(103.0).change, SledChange::kLineExtended);
    EXPECT_EQ(event.sled().knives.count, before.knives.count);
    EXPECT_EQ(next_of(event).kind, PullKind::kCompetition);
}

// Where the average would get near the furthest line, far more than the
// best few would full-pull every line: heavier, by the steps from the average to 7 m short of the
// furthest line, and the test puller pulls again on it.
TEST(Event, PastTheFurthestLineTheSledGoesHeavier) {
    Event event = six_expected(with_three_lines(), 80.0, 110.0);
    const Outcome heavier = event.record(95.0);  // the average 120 m
    EXPECT_EQ(heavier.change, SledChange::kHeavier);
    EXPECT_EQ(heavier.steps, 2) << "7 m over 113 m, a step 5 m";
    EXPECT_EQ(event.full_pull_m(), 100.0);
    EXPECT_EQ(next_of(event).kind, PullKind::kTest);
    // From half the 7 m gap past 113 m, far more than the best few would
    // full-pull 120 m: 116 m keeps it, 117 m one step heavier.
    Event near = six_expected(with_three_lines(), 106.0, 106.0);
    EXPECT_EQ(near.record(116.0).change, SledChange::kLineExtended);
    EXPECT_EQ(near.full_pull_m(), 120.0);
    Event too_near = six_expected(with_three_lines(), 106.0, 106.0);
    const Outcome one = too_near.record(117.0);
    EXPECT_EQ(one.change, SledChange::kHeavier);
    EXPECT_EQ(one.steps, 1);
    // A class with 110 m only: 106 m is past 105 m, half its 10 m gap past
    // 100 m.
    Event only_110 = make(6);
    EXPECT_EQ(only_110.record(106.0).change, SledChange::kHeavier);
}

// The pull-off is never on a line short of the main round's: after a main
// round on 120 m, the pull-off's line is 120 m though the rules say 115 m.
TEST(Event, ThePullOffIsOnTheMainRoundsLineIfFurther) {
    Rules rules = with_three_lines();
    rules.pull_off_full_pull_m = 115.0;
    Event event = six_expected(rules, 106.0, 106.0);
    ASSERT_EQ(event.record(112.0).change, SledChange::kLineExtended);
    ASSERT_EQ(event.full_pull_m(), 120.0);
    bool pulled_off = false;
    (void)run(event, [&](const Pull& p) {
        if (p.kind == PullKind::kPullOff) {
            pulled_off = true;
            EXPECT_EQ(event.full_pull_m(), 120.0);
            return 118.0;
        }
        return p.puller < 2 ? 120.0 : 105.0;
    });
    EXPECT_TRUE(pulled_off);
    for (const Standing& s : event.standings()) {
        if (s.pull_off_rounds > 0) {
            EXPECT_EQ(s.pull_off_distance_m(), 118.0) << "118 m short of 120 m: no full pull";
        }
    }
}

// An easy test pull makes the sled heavier, enough that a pull like it
// stops at the line. The next puller tests the new sled; the first test
// puller cannot keep their pull and re-pulls after the 6th pull.
TEST(Event, EasyTestPullMakesTheSledHeavier) {
    Event event = make(10);
    const int before = knives(event);
    const Outcome outcome = event.record(118.0);
    EXPECT_EQ(outcome.change, SledChange::kHeavier);
    EXPECT_EQ(outcome.steps, 4);
    EXPECT_EQ(knives(event), before + 4);
    EXPECT_EQ(event.full_pull_m(), 100.0);
    EXPECT_EQ(next_of(event).kind, PullKind::kTest);

    const std::vector<Pull> pulls = run(event, [](const Pull&) { return 92.0; });
    // Pulls 2 to 6 (puller 1 tests, no change), then puller 0 again.
    ASSERT_GE(pulls.size(), 6U);
    EXPECT_EQ(pulls[5].puller, 0);
    EXPECT_EQ(pulls[5].kind, PullKind::kRepull);
}

// A short test pull makes the sled lighter, and the test puller may keep it.
TEST(Event, ShortTestPullMakesTheSledLighter) {
    Event event = make(8);
    const int before = knives(event);
    const Outcome outcome = event.record(80.0);
    EXPECT_EQ(outcome.change, SledChange::kLighter);
    EXPECT_EQ(outcome.steps, 2);
    EXPECT_EQ(knives(event), before - 2);
    EXPECT_EQ(next_of(event).kind, PullKind::kTest);
}

// A lighter step takes a knife out and moves the push-down a step later;
// with no knives left, only the push-down moves. The push-down moves only
// for a field that gets to it: one that stops short of it does not.
TEST(Event, ALighterStepTakesAKnifeAndMovesThePushdown) {
    sled::Params sled = sled::testing::reference_params();
    sled.knives.count = 1;
    sled.pushdown_start_m = 60.0;
    Event event = make(4, sled);
    const Outcome outcome = event.record(75.0);  // 3 steps: 15 m short of 90 m
    ASSERT_EQ(outcome.change, SledChange::kLighter);
    EXPECT_EQ(outcome.steps, 3);
    EXPECT_EQ(knives(event), 0);
    EXPECT_EQ(event.sled().pushdown_start_m, sled.pushdown_start_m + outcome.steps * kRules.step_m);

    // Stopping at 55 m, short of the push-down: the knife comes out, the
    // push-down stays, and the other steps take box weight.
    Event short_of_it = make(4, sled);
    ASSERT_EQ(short_of_it.record(55.0).change, SledChange::kLighter);
    EXPECT_EQ(knives(short_of_it), 0);
    EXPECT_EQ(short_of_it.sled().pushdown_start_m, sled.pushdown_start_m);
    EXPECT_LT(short_of_it.sled().box_mass_kg, sled.box_mass_kg);
}

// With the knives out and the push-down where the field does not get to
// (here past the line), a lighter step takes a tenth of the box out
// instead: moving the push-down would change nothing. A heavy, wet track's
// field that stops at the start is lightened so.
TEST(Event, WithNothingElseLeftALighterStepTakesBoxWeightOut) {
    sled::Params sled = sled::testing::reference_params();
    sled.knives.count = 0;
    sled.pushdown_start_m = kRules.max_distance_m - kRules.step_m;
    Event event = make(4, sled);
    const Outcome outcome = event.record(75.0);  // 3 steps: 15 m short of 90 m
    ASSERT_EQ(outcome.change, SledChange::kLighter);
    ASSERT_EQ(outcome.steps, 3);
    EXPECT_EQ(event.sled().pushdown_start_m, sled.pushdown_start_m) << "out of the field's reach";
    EXPECT_EQ(knives(event), 0);
    EXPECT_DOUBLE_EQ(event.sled().box_mass_kg, sled.box_mass_kg * 0.9 * 0.9 * 0.9);

    // While knives are left, the box stays as it is.
    sled::Params with_knives = sled::testing::reference_params();
    with_knives.pushdown_start_m = kRules.max_distance_m;
    Event knives_first = make(4, with_knives);
    ASSERT_EQ(knives_first.record(80.0).change, SledChange::kLighter);
    EXPECT_EQ(knives_first.sled().box_mass_kg, with_knives.box_mass_kg);
    EXPECT_LT(knives(knives_first), with_knives.knives.count);
}

// One test pull far short of its tractor's trials is put down to tractor
// trouble; a second in a row says the sled is too heavy for the day, and
// the operator judges it.
TEST(Event, TwoTroublesInARowAreTheSled) {
    Rules rules = kRules;
    rules.trouble_share = 0.6;
    const std::vector<int> order = in_order(4);
    std::optional<Event> made = Event::create(rules, sled::testing::reference_params(), order);
    if (!made) {
        FAIL() << "the event was refused";
    }
    Event event = made.value();
    for (int i = 0; i < 4; ++i) {
        event.expect(i, 80.0);
    }
    EXPECT_EQ(event.record(5.0).change, SledChange::kTroubleSuspected);
    EXPECT_EQ(next_of(event).kind, PullKind::kTest);
    EXPECT_EQ(event.record(6.0).change, SledChange::kLighter) << "the sled, not the tractors";
}

// The operator weighs a test pull by who pulled it: a weak tractor's short
// pull leaves the sled when the field's average would still reach the
// target; a full pull by the strongest with the average well short of the
// line leaves the sled; far short of what a tractor should do is trouble
// with the tractor, and the next one tests.
TEST(Event, TheOperatorWeighsATestPullByItsTractor) {
    Rules rules = kRules;
    rules.trouble_share = 0.6;
    const std::vector<int> order = in_order(6);
    // Puller 0 the weakest, 5 the strongest: 20 m apart.
    const auto made = [&](std::span<const int> running_order) {
        std::optional<Event> event =
            Event::create(rules, sled::testing::reference_params(), running_order);
        if (!event) {
            std::abort();
        }
        Event out = *event;
        for (int i = 0; i < 6; ++i) {
            out.expect(i, 80.0 + 4.0 * i);
        }
        return out;
    };
    Event weak = made(order);
    EXPECT_EQ(weak.record(82.0).change, SledChange::kNone)
        << "82 m by the weakest: the average would get 92 m";
    Event weak_short = made(order);
    EXPECT_EQ(weak_short.record(66.0).change, SledChange::kLighter)
        << "the average would get only 76 m";

    std::vector<int> strongest_first = order;
    std::swap(strongest_first[0], strongest_first[5]);
    Event strong = made(strongest_first);
    strong.expect(5, 125.0);  // far stronger than the rest
    EXPECT_EQ(strong.record(112.0).change, SledChange::kNone)
        << "the strongest's full pull, the average about 81 m: the sled is right";
    Event far_past = made(strongest_first);
    EXPECT_EQ(far_past.record(112.0).change, SledChange::kLineExtended)
        << "the strongest only 10 m ahead of the average: it would get past 100 m, not 110 m";

    Event trouble = made(order);
    EXPECT_EQ(trouble.record(40.0).change, SledChange::kTroubleSuspected)
        << "40 m where 80 m was expected";
    EXPECT_EQ(next_of(trouble).kind, PullKind::kTest) << "the next puller tests";
}

// The sled is set for the field as a whole: one tractor far stronger than
// the rest (a player who built theirs up) moves the average a little, not
// the sled to its own measure. Judged by the strongest, a rival's short
// test pull on a sled far too heavy for the field would leave it, since the
// strong one would still get there; judged by the average, it is lightened.
TEST(Event, OneFarStrongerTractorDoesNotSetTheSled) {
    const std::vector<int> order = in_order(10);
    const auto made = [&](double strongest_m) {
        std::optional<Event> event =
            Event::create(kRules, sled::testing::reference_params(), order);
        if (!event) {
            std::abort();
        }
        Event out = *event;
        // Puller 0, the first to pull, expected at 60 m; the others up to
        // 76 m; the tenth, last in the order, as given.
        for (int i = 0; i < 9; ++i) {
            out.expect(i, 60.0 + 2.0 * i);
        }
        out.expect(9, strongest_m);
        return out;
    };
    // A tenth like the others: the average 69 m, 9 m more than puller 0.
    // An 84 m test pull says the average would get 93 m: the sled is right.
    Event even = made(78.0);
    EXPECT_EQ(even.record(84.0).change, SledChange::kNone);
    // A tenth expected at 160 m moves the average up 8.2 m, to 77.2 m. A
    // 40 m test pull: the average would get 57.2 m, 32.8 m short of the
    // target, so lighter by the most steps at once. (The strongest would
    // still get 140 m: by its measure the sled would stay far too heavy.)
    Event outlier = made(160.0);
    const Outcome lighter = outlier.record(40.0);
    EXPECT_EQ(lighter.change, SledChange::kLighter) << "the sled is set for the field";
    EXPECT_EQ(lighter.steps, kRules.max_steps_per_change);
}

// A full pull makes the sled heavier where the field's average would get
// past every line: by the steps the average is over where it should stop,
// and one at least. A full pull by the strongest with the average on the
// target leaves it.
TEST(Event, AFullPullMakesItHeavierForTheAverage) {
    const std::vector<int> order = in_order(10);
    const auto made = [&](int first) {
        std::vector<int> running = order;
        std::swap(running[0], running[static_cast<std::size_t>(first)]);
        std::optional<Event> event =
            Event::create(kRules, sled::testing::reference_params(), running);
        if (!event) {
            std::abort();
        }
        Event out = *event;
        // Expected at 60 to 76 m, and the last at 90 m: the average 70.2 m.
        for (int i = 0; i < 9; ++i) {
            out.expect(i, 60.0 + 2.0 * i);
        }
        out.expect(9, 90.0);
        return out;
    };
    // The weakest (60 m) pulls 112 m: the average would get 122.2 m, past
    // the furthest line (110 m) and 22.2 m over 100 m, the 90 m target as
    // far short of it as the target is of 100 m: more steps than one change
    // takes.
    Event weak = made(0);
    const Outcome far = weak.record(112.0);
    EXPECT_EQ(far.change, SledChange::kHeavier);
    EXPECT_EQ(far.steps, kRules.max_steps_per_change);
    // The strongest (90 m) pulls 110 m: the average would get 90.2 m, on
    // the target. The best pull it the whole way, as meant: the sled and
    // the 100 m line stay.
    Event strong = made(9);
    EXPECT_EQ(strong.record(110.0).change, SledChange::kNone);
    EXPECT_EQ(strong.full_pull_m(), 100.0);
}

// After one change, the next test changes the sled again only if it
// misses by more than half a step.
TEST(Event, AfterAChangeOnlyAClearMissChangesItAgain) {
    Event event = make(6);
    ASSERT_EQ(event.record(80.0).change, SledChange::kLighter);
    EXPECT_EQ(event.record(88.0).change, SledChange::kNone) << "2 m short of 90 m";
    Event again = make(6);
    ASSERT_EQ(again.record(80.0).change, SledChange::kLighter);
    EXPECT_EQ(again.record(70.0).change, SledChange::kLighter) << "20 m short";
    // A full pull is a full pull, however soon after a change.
    Event full = make(6);
    ASSERT_EQ(full.record(80.0).change, SledChange::kLighter);
    EXPECT_EQ(full.record(110.5).change, SledChange::kHeavier);
}

// A test puller who re-pulls pulls again after the 6th pull; one who keeps
// does not.
TEST(Event, RepullComesAfterTheSixthPull) {
    for (const bool keep : {true, false}) {
        Event event = make(10);
        const std::vector<Pull> pulls =
            run(event, [](const Pull&) { return 95.0; }, [&](const Event&) { return keep; });
        const auto repulls =
            std::ranges::count_if(pulls, [](const Pull& p) { return p.kind == PullKind::kRepull; });
        EXPECT_EQ(repulls, keep ? 0 : 1);
        if (!keep) {
            EXPECT_EQ(pulls[6].puller, 0);
            EXPECT_EQ(pulls[6].kind, PullKind::kRepull);
        }
    }
}

// In a small field the decision is due at the end of the round at the
// latest.
TEST(Event, DecisionIsDueByTheEndOfTheRound) {
    Event event = make(2);
    event.record(95.0);
    event.record(93.0);
    EXPECT_EQ(event.decision_due(), 0);
}

// Every full pull qualifies; with fewer than four, the best runs from 90 m
// on fill the places. Shorter runs never qualify.
TEST(Event, QualifyingFillsUpWithTheBestFromNinetyMetres) {
    // Puller 0 tests at 95 m and keeps it; then 100, 89, 93, 91, 100, 70.
    constexpr std::array<double, 7> kReach = {95.0, 100.0, 89.0, 93.0, 91.0, 100.0, 70.0};
    Event event = make(7);
    const std::vector<Pull> pulls = run(event, [&](const Pull& p) {
        return p.kind == PullKind::kPullOff ? 80.0 : kReach[static_cast<std::size_t>(p.puller)];
    });
    std::vector<int> pull_off;
    for (const Pull& p : pulls) {
        if (p.kind == PullKind::kPullOff) {
            pull_off.push_back(p.puller);
        }
    }
    EXPECT_EQ(pull_off, (std::vector<int>{0, 1, 3, 5})) << "full pulls 1 and 5, then 95 and 93";
}

// Runs the event to its end as run() does; the pullers in `broken` break
// their engine in their first counting pull. Returns the pull-off's pullers
// in order.
std::vector<int> run_breaking(Event& event, const std::array<double, 7>& reach,
                              const std::vector<int>& broken) {
    std::vector<int> pull_off;
    std::vector<int> broke;
    while (!event.finished()) {
        if (event.decision_due()) {
            event.decide(event.suggested_keep());
            continue;
        }
        const Pull pull = next_of(event);
        if (pull.kind == PullKind::kPullOff) {
            pull_off.push_back(pull.puller);
            event.record(80.0);
            continue;
        }
        const bool breaks = std::ranges::find(broken, pull.puller) != broken.end() &&
                            std::ranges::find(broke, pull.puller) == broke.end();
        if (breaks) {
            broke.push_back(pull.puller);
        }
        event.record(reach[static_cast<std::size_t>(pull.puller)], breaks);
    }
    return pull_off;
}

int place_of(Event& event, int puller) {
    for (const Standing& s : event.standings()) {
        if (s.puller == puller) {
            return s.place;
        }
    }
    return 0;
}

// A puller whose engine broke pulls no more: their place in the pull-off
// stays empty (the next best is not filled in), and they take the place
// after those who pull it off; two broken share it.
TEST(Event, ABrokenEngineLeavesItsPullOffPlaceEmpty) {
    // Puller 0 tests at 95 m and keeps it; the pull-off is 0, 1, 3 and 5.
    constexpr std::array<double, 7> kReach = {95.0, 100.0, 89.0, 93.0, 91.0, 100.0, 70.0};
    Event one = make(7);
    EXPECT_EQ(run_breaking(one, kReach, {1}), (std::vector<int>{0, 3, 5}))
        << "puller 4 (91 m) is not filled in";
    EXPECT_EQ(place_of(one, 1), 4);
    EXPECT_EQ(place_of(one, 4), 5);
    EXPECT_EQ(one.pulls_ahead(1), 0);

    Event two = make(7);
    EXPECT_EQ(run_breaking(two, kReach, {1, 5}), (std::vector<int>{0, 3}));
    EXPECT_EQ(place_of(two, 1), 3);
    EXPECT_EQ(place_of(two, 5), 3) << "shared";
    EXPECT_EQ(place_of(two, 4), 5);

    // Three broken: one left in, the winner without a pull-off.
    Event three = make(7);
    EXPECT_TRUE(run_breaking(three, kReach, {1, 3, 5}).empty());
    EXPECT_EQ(place_of(three, 0), 1);
    EXPECT_EQ(place_of(three, 1), 2);
    EXPECT_EQ(place_of(three, 3), 2);
    EXPECT_EQ(place_of(three, 5), 2);
}

const Standing& line_of(Event& event, int puller) {
    for (const Standing& s : event.standings()) {
        if (s.puller == puller) {
            return s;
        }
    }
    std::abort();
}

// Leaving the event before ever hooking on is a DNS: the puller's pulls go,
// the next puller tests the sled, and they rank last, behind a
// disqualified pull too.
TEST(Event, LeavingBeforeHookingOnIsADnsAndLast) {
    Event event = make(6);
    ASSERT_EQ(next_of(event).puller, 0);
    EXPECT_FALSE(event.started(0));
    EXPECT_TRUE(event.withdraw(0, false));
    EXPECT_FALSE(event.withdraw(0, false)) << "once";
    EXPECT_FALSE(event.withdraw(6, false)) << "outside the field";
    EXPECT_EQ(next_of(event).puller, 1);
    EXPECT_EQ(next_of(event).kind, PullKind::kTest) << "the next puller tests";
    EXPECT_EQ(event.pulls_ahead(0), 0);
    std::vector<Pull> pulls;
    while (!event.finished()) {
        if (event.decision_due()) {
            event.decide(event.suggested_keep());
            continue;
        }
        const Pull pull = next_of(event);
        pulls.push_back(pull);
        if (pull.puller == 2 && pull.kind != PullKind::kPullOff) {
            event.record_disqualified();
        } else {
            event.record(95.0);
        }
    }
    EXPECT_TRUE(std::ranges::none_of(pulls, [](const Pull& p) { return p.puller == 0; }));
    const std::span<const Standing> standings = event.standings();
    ASSERT_EQ(standings.size(), 6U);
    EXPECT_EQ(standings.back().puller, 0);
    EXPECT_EQ(standings.back().place, 6);
    EXPECT_TRUE(standings.back().withdrawn);
    EXPECT_TRUE(standings.back().did_not_start);
    EXPECT_EQ(standings.back().distance_m, 0.0);
    EXPECT_TRUE(standings[4].disqualified);
    EXPECT_FALSE(event.withdraw(1, false)) << "the event is over";
}

// Once hooked on, in the pull left or in an earlier one at the event (a
// disqualified test pull too), leaving is a DNF: last, but started.
TEST(Event, LeavingAfterHookingOnIsADnf) {
    Event hooked = make(4);
    EXPECT_TRUE(hooked.withdraw(0, true));
    run(hooked, [](const Pull&) { return 95.0; });
    EXPECT_TRUE(line_of(hooked, 0).withdrawn);
    EXPECT_FALSE(line_of(hooked, 0).did_not_start);
    EXPECT_EQ(line_of(hooked, 0).place, 4);

    Event pulled = make(8);
    pulled.record_disqualified();
    EXPECT_TRUE(pulled.started(0));
    while (pulled.decision_due() || next_of(pulled).puller != 0) {
        if (pulled.decision_due()) {
            pulled.decide(true);
        } else {
            pulled.record(95.0);
        }
    }
    ASSERT_EQ(next_of(pulled).kind, PullKind::kRepull);
    EXPECT_TRUE(pulled.withdraw(0, false));
    run(pulled, [](const Pull&) { return 95.0; });
    EXPECT_FALSE(line_of(pulled, 0).did_not_start);
    EXPECT_EQ(line_of(pulled, 0).place, 8);
}

// Leaving the pull-off keeps a place in it, after those who pull it off
// and ahead of those who did not make it, as a broken engine does; no one
// is filled in.
TEST(Event, LeavingThePullOffIsLastInIt) {
    // Puller 0 tests at 95 m and keeps it; the pull-off is 0, 1, 3 and 5.
    constexpr std::array<double, 7> kReach = {95.0, 100.0, 89.0, 93.0, 91.0, 100.0, 70.0};
    Event event = make(7);
    std::vector<int> pull_off;
    while (!event.finished()) {
        if (event.decision_due()) {
            event.decide(event.suggested_keep());
            continue;
        }
        const Pull pull = next_of(event);
        if (pull.kind != PullKind::kPullOff) {
            event.record(kReach[static_cast<std::size_t>(pull.puller)]);
        } else if (pull.puller == 3) {
            EXPECT_TRUE(event.withdraw(3, false));
        } else {
            pull_off.push_back(pull.puller);
            event.record(80.0);
        }
    }
    EXPECT_EQ(pull_off, (std::vector<int>{0, 1, 5}));
    const Standing& left = line_of(event, 3);
    EXPECT_TRUE(left.withdrawn);
    EXPECT_FALSE(left.did_not_start);
    EXPECT_EQ(left.place, 4);
    EXPECT_EQ(left.distance_m, 93.0) << "the main round's pull stays";
    EXPECT_EQ(place_of(event, 4), 5);
}

// A puller who stopped short and moved back had the chain on: leaving
// their next pull before hooking on is a DNF, not a DNS.
TEST(Event, AMoveBackCountsAsStarted) {
    Event event = make(8);
    ASSERT_GT(event.defer(kDeferPlaces), 0);
    EXPECT_TRUE(event.started(0));
    while (event.decision_due() || next_of(event).puller != 0) {
        if (event.decision_due()) {
            event.decide(true);
        } else {
            event.record(95.0);
        }
    }
    EXPECT_TRUE(event.withdraw(0, false));
    run(event, [](const Pull&) { return 95.0; });
    EXPECT_TRUE(line_of(event, 0).withdrawn);
    EXPECT_FALSE(line_of(event, 0).did_not_start);
}

// Leaving with a counting pull already recorded (a pull that ended before
// its puller left): the pull's disqualification stands, so it scores
// nothing, and the puller is still last.
TEST(Event, ARecordedPullStandsOnLeaving) {
    Event event = make(6);
    event.record(95.0);  // puller 0's test pull, kept below
    while (!event.decision_due()) {
        event.record(95.0);
    }
    event.decide(false);  // a re-pull for puller 0
    while (next_of(event).puller != 0) {
        if (event.decision_due()) {
            event.decide(true);
        } else {
            event.record(95.0);
        }
    }
    event.record_disqualified();  // the re-pull: out of bounds
    EXPECT_TRUE(event.withdraw(0, false));
    run(event, [](const Pull&) { return 95.0; });
    const Standing& left = line_of(event, 0);
    EXPECT_TRUE(left.withdrawn);
    EXPECT_TRUE(left.disqualified) << "the out-of-bounds pull stands";
    EXPECT_EQ(left.place, 6);
}

// Leaving in a second pull-off round: behind those who pull that round,
// ahead of those out in the first.
TEST(Event, LeavingASecondPullOffRound) {
    Event event = make(5);
    std::vector<int> second_round;
    while (!event.finished()) {
        if (event.decision_due()) {
            event.decide(true);
            continue;
        }
        const Pull pull = next_of(event);
        if (pull.kind != PullKind::kPullOff) {
            event.record(100.0);  // everyone full: all in the pull-off
        } else if (pull.pull_off_round == 1) {
            // Pullers 0 and 1 reach the pull-off line, the rest do not.
            event.record(pull.puller <= 1 ? 120.0 : 110.0 - pull.puller);
        } else if (pull.puller == 0) {
            EXPECT_TRUE(event.withdraw(0, false));
        } else {
            second_round.push_back(pull.puller);
            event.record(115.0);
        }
    }
    EXPECT_EQ(second_round, (std::vector<int>{1}));
    EXPECT_EQ(place_of(event, 1), 1);
    EXPECT_EQ(place_of(event, 0), 2) << "behind the second round, ahead of the first";
    EXPECT_FALSE(line_of(event, 0).did_not_start);
    EXPECT_EQ(place_of(event, 2), 3);
}

// A test pull in which the engine broke counts as it is: no keep-or-
// re-pull, and the next puller tests the sled.
TEST(Event, ABrokenTestPullCountsAndTheNextPullerTests) {
    Event event = make(4);
    ASSERT_EQ(next_of(event).kind, PullKind::kTest);
    const sled::Params before = event.sled();
    event.record(40.0, true);
    EXPECT_EQ(event.sled().box_mass_kg, before.box_mass_kg) << "says nothing about the sled";
    EXPECT_EQ(next_of(event).kind, PullKind::kTest);
    EXPECT_EQ(next_of(event).puller, 1);
    EXPECT_EQ(event.pulls_ahead(0), 0);
    run(event, [](const Pull&) { return 60.0; });
    bool counted = false;
    for (const Standing& s : event.standings()) {
        if (s.puller == 0) {
            counted = s.distance_m == 40.0 && s.engine_broke;
        }
    }
    EXPECT_TRUE(counted);
}

// The pulls a puller may still pull: their pull and a place in the
// pull-off at first, the pull-off alone while their pull may qualify, none
// once it cannot or the event is over; whoever pulls next has one ahead.
TEST(Event, CountsThePullsAPullerMayStillPull) {
    constexpr std::array<double, 7> kReach = {95.0, 100.0, 89.0, 93.0, 91.0, 100.0, 70.0};
    Event event = make(7);
    EXPECT_EQ(event.pulls_ahead(6), 2) << "a pull and the pull-off";
    EXPECT_EQ(event.pulls_ahead(-1), 0);
    EXPECT_EQ(event.pulls_ahead(7), 0);
    while (!event.finished()) {
        if (const std::optional<int> due = event.decision_due()) {
            EXPECT_EQ(event.pulls_ahead(*due), 2) << "a re-pull, and the pull-off";
            event.decide(event.suggested_keep());
            continue;
        }
        const Pull pull = next_of(event);
        EXPECT_GE(event.pulls_ahead(pull.puller), 1);
        event.record(
            pull.kind == PullKind::kPullOff ? 80.0 : kReach[static_cast<std::size_t>(pull.puller)]);
        if (pull.kind == PullKind::kCompetition && pull.puller == 1) {
            EXPECT_EQ(event.pulls_ahead(1), 1) << "a full pull: the pull-off";
        }
        if (pull.kind == PullKind::kCompetition && pull.puller == 6) {
            EXPECT_EQ(event.pulls_ahead(6), 0) << "70 m cannot qualify";
            EXPECT_EQ(event.pulls_ahead(2), 0) << "89 m cannot qualify";
        }
        if (pull.kind == PullKind::kPullOff) {
            EXPECT_EQ(event.pulls_ahead(pull.puller), 0) << "80 m: no further round";
        }
    }
    for (int puller = 0; puller < 7; ++puller) {
        EXPECT_EQ(event.pulls_ahead(puller), 0) << puller;
    }
}

// In a pull-off a puller still to pull, or one who reached the pull-off
// line, may pull another round while rounds are left.
TEST(Event, CountsAFurtherPullOffRound) {
    Event tied = make(4);
    bool checked = false;
    while (!tied.finished()) {
        if (tied.decision_due()) {
            tied.decide(true);
            continue;
        }
        const Pull pull = next_of(tied);
        if (pull.kind == PullKind::kPullOff && pull.pull_off_round == 1 && !checked) {
            EXPECT_EQ(tied.pulls_ahead(pull.puller), 2) << "this round and maybe one more";
            tied.record(120.0);
            EXPECT_EQ(tied.pulls_ahead(pull.puller), 1) << "at the line: maybe one more";
            checked = true;
            continue;
        }
        tied.record(pull.kind == PullKind::kPullOff ? 90.0 : 100.0);
    }
    EXPECT_TRUE(checked);

    // Every pull-off round tied at the line: in the last round none more.
    Event always = make(4);
    bool last_checked = false;
    while (!always.finished()) {
        if (always.decision_due()) {
            always.decide(true);
            continue;
        }
        const Pull pull = next_of(always);
        if (pull.pull_off_round == kMaxPullOffRounds && !last_checked) {
            EXPECT_EQ(always.pulls_ahead(pull.puller), 1) << "the last round: no further one";
            last_checked = true;
        }
        always.record(pull.kind == PullKind::kPullOff ? 120.0 : 100.0);
    }
    EXPECT_TRUE(last_checked);
}

// The main round on `test_m` by the test puller, `full_pulls` of the others
// at the line it left, the rest short: the line, and how many steps heavier
// the first pull-off's sled is.
struct FirstPullOff {
    double line_m = 0.0;
    int steps = 0;
};

FirstPullOff first_pull_off(double test_m, int full_pulls) {
    Event event = make(12, sled::testing::reference_params(), with_three_lines());
    const int before = knives(event);
    while (event.decision_due() || next_of(event).kind != PullKind::kPullOff) {
        if (event.decision_due()) {
            event.decide(true);
            continue;
        }
        const Pull pull = next_of(event);
        if (pull.kind == PullKind::kTest) {
            event.record(test_m);
            continue;
        }
        const double short_by_m = pull.puller <= full_pulls ? 0.0 : 5.0;
        event.record(event.full_pull_m() - short_by_m);
    }
    return {.line_m = event.main_line_m(), .steps = knives(event) - before};
}

// A full pull was stopped at the line and shows no margin; the line does.
// On the 100 m line the pull-off is on the sled nearly as it was, with its
// line at 120 m; the further out the main round's line already was, the
// heavier its sled, up to the class's most.
TEST(Event, TheFirstPullOffIsTheHeavierTheFurtherOutTheLineWas) {
    constexpr int kFullPulls = 3;
    const auto expect = [](double test_m, double line_m, int steps) {
        const FirstPullOff made = first_pull_off(test_m, kFullPulls);
        EXPECT_EQ(made.line_m, line_m);
        EXPECT_EQ(made.steps, steps) << line_m;
    };
    expect(95.0, 100.0, 1);
    expect(101.0, 110.0, 4);
    expect(107.0, 115.0, 6);
    expect(112.0, 120.0, 8);
}

// Every full pull more than there are places makes it a step heavier still,
// up to the same most; without one it is a single step, whatever the line.
TEST(Event, TheFirstPullOffIsHeavierForMoreFullPullsThanPlaces) {
    const int places = kRules.pull_off_places;
    EXPECT_EQ(first_pull_off(95.0, places).steps, 1);
    EXPECT_EQ(first_pull_off(95.0, places + 3).steps, 3);
    EXPECT_EQ(first_pull_off(101.0, places + 3).steps, 7);
    EXPECT_EQ(first_pull_off(112.0, places + 3).steps, kRules.first_pull_off_max_steps);
    EXPECT_EQ(first_pull_off(112.0, 0).steps, 1);
}

// When several pullers reach the pull-off line (120 m) again, another,
// heavier pull-off follows among them; it ends when at most one gets to
// the line. Each round's distance stays in the standings.
TEST(Event, PullOffsRepeatUntilOneIsStrongest) {
    Event event = make(5);
    const std::vector<Pull> pulls = run(event, [](const Pull& p) {
        if (p.kind != PullKind::kPullOff) {
            return 95.0 + p.puller;  // nobody full-pulls: 95 to 99 m
        }
        if (p.pull_off_round == 1) {
            return p.puller >= 3 ? 125.0 : 96.0;  // two full pulls again
        }
        return p.puller == 4 ? 99.0 : 97.0;
    });
    EXPECT_EQ(pulls.back().pull_off_round, 2);
    const std::span<const Standing> standings = event.standings();
    EXPECT_EQ(standings[0].puller, 4);
    EXPECT_EQ(standings[0].place, 1);
    EXPECT_EQ(standings[0].pull_off_distances_m[0], 120.0) << "capped at the pull-off line";
    EXPECT_EQ(standings[0].pull_off_distances_m[1], 99.0);
    EXPECT_EQ(standings[1].puller, 3);
    EXPECT_EQ(standings[1].pull_off_rounds, 2);
    EXPECT_EQ(standings[1].pull_off_distances_m[1], 97.0);
    EXPECT_EQ(standings[2].pull_off_rounds, 1);
    EXPECT_EQ(standings[2].pull_off_distances_m[0], 96.0);
    EXPECT_EQ(standings.size(), 5U);
}

// A second pull-off follows pulls of at least 120 m, so its sled is made
// heavier by twice the first's steps, and at least as many as the
// operator changes at once.
TEST(Event, ASecondPullOffTakesTheMostStepsAtOnce) {
    Event event = make(5);
    std::array<int, 3> knives_in_round{};
    run(event, [&](const Pull& p) {
        if (p.kind != PullKind::kPullOff) {
            return 95.0 + p.puller;
        }
        knives_in_round[static_cast<std::size_t>(p.pull_off_round)] = knives(event);
        if (p.pull_off_round == 1) {
            return p.puller >= 3 ? 125.0 : 96.0;
        }
        return p.puller == 4 ? 99.0 : 97.0;
    });
    EXPECT_EQ(knives_in_round[2] - knives_in_round[1], kRules.max_steps_per_change);
}

// A further pull-off follows full pulls on the pull-off line: at least the
// most at once heavier after a first of one step, twice that for a third.
TEST(Event, FurtherPullOffsAreFarHeavier) {
    Event event = make(5);
    std::array<int, 4> knives_in_round{};
    knives_in_round[0] = knives(event);
    const std::vector<Pull> pulls = run(event, [&](const Pull& p) {
        if (p.kind != PullKind::kPullOff) {
            constexpr std::array<double, 5> kMain = {95.0, 95.0, 95.0, 100.0, 101.0};
            return kMain.at(static_cast<std::size_t>(p.puller));
        }
        knives_in_round[static_cast<std::size_t>(p.pull_off_round)] = knives(event);
        if (p.pull_off_round < 3) {
            return p.puller >= 3 ? 120.0 : 96.0;
        }
        return p.puller == 4 ? 99.0 : 97.0;
    });
    EXPECT_EQ(pulls.back().pull_off_round, 3);
    const int steps = kRules.max_steps_per_change;
    EXPECT_EQ(knives_in_round[1] - knives_in_round[0], 1) << "the line at 100 m";
    EXPECT_EQ(knives_in_round[2] - knives_in_round[1], steps) << "the most at once";
    EXPECT_GT(knives_in_round[3], knives_in_round[2]) << "heavier still, up to the sled's most";
}

// In a pull-off only the pull-off line (120 m) is a full pull: two pullers
// past the main round's line but short of 120 m decide it in one round.
TEST(Event, PullOffFullPullIsAtThePullOffLine) {
    Event event = make(5);
    const std::vector<Pull> pulls = run(event, [](const Pull& p) {
        if (p.kind != PullKind::kPullOff) {
            return 95.0 + p.puller;
        }
        return p.puller == 4 ? 115.0 : 110.0;
    });
    EXPECT_EQ(pulls.back().pull_off_round, 1);
    const std::span<const Standing> standings = event.standings();
    EXPECT_EQ(standings[0].puller, 4);
    EXPECT_EQ(standings[0].pull_off_distance_m(), 115.0);
    EXPECT_EQ(standings[1].pull_off_distance_m(), 110.0);
}

// The pull-off's places fill up with the best runs from 20 m short of the
// line in force: 80 m on the 100 m line, so a full pull, 95, 82 and 81 m
// make the pull-off and 79 m does not.
TEST(Event, QualifyingFromTwentyMetresShortOfTheLine) {
    Rules rules = kRules;
    rules.qualifying_below_line_m = 20.0;
    // Puller 0 tests at 95 m (the sled stays) and pulls 95 m again.
    constexpr std::array<double, 6> kReach = {95.0, 100.0, 79.0, 82.0, 70.0, 81.0};
    Event event = make(6, sled::testing::reference_params(), rules);
    const std::vector<Pull> pulls = run(event, [&](const Pull& p) {
        return p.kind == PullKind::kPullOff ? 80.0 : kReach[static_cast<std::size_t>(p.puller)];
    });
    std::vector<int> pull_off;
    for (const Pull& p : pulls) {
        if (p.kind == PullKind::kPullOff) {
            pull_off.push_back(p.puller);
        }
    }
    EXPECT_EQ(pull_off, (std::vector<int>{0, 1, 3, 5}));
}

// With the line moved to 110 m by a test pull, qualifying starts at 90 m.
TEST(Event, QualifyingFollowsTheExtendedLine) {
    Rules rules = kRules;
    rules.qualifying_below_line_m = 20.0;
    // Puller 0 tests at 104 m: the line moves to 110 m; they keep it.
    constexpr std::array<double, 5> kReach = {104.0, 95.0, 89.0, 91.0, 60.0};
    Event event = make(5, sled::testing::reference_params(), rules);
    const std::vector<Pull> pulls = run(event, [&](const Pull& p) {
        return p.kind == PullKind::kPullOff ? 80.0 : kReach[static_cast<std::size_t>(p.puller)];
    });
    ASSERT_EQ(event.main_line_m(), 110.0);
    std::vector<int> pull_off;
    for (const Pull& p : pulls) {
        if (p.kind == PullKind::kPullOff) {
            pull_off.push_back(p.puller);
        }
    }
    EXPECT_EQ(pull_off, (std::vector<int>{0, 1, 3})) << "104, 95 and 91 m; not 89 m";
}

// Equal results share a place; the next place counts both.
TEST(Event, EqualResultsShareAPlace) {
    Event event = make(4);
    run(event, [](const Pull& p) {
        if (p.kind == PullKind::kPullOff) {
            return 80.0;
        }
        return p.puller == 3 ? 70.0 : 95.0;
    });
    const std::span<const Standing> standings = event.standings();
    ASSERT_EQ(standings.size(), 4U);
    EXPECT_EQ(standings[0].place, 1);
    EXPECT_EQ(standings[1].place, 1);
    EXPECT_EQ(standings[2].place, 1);
    EXPECT_EQ(standings[3].place, 4);
}

// Guests (the last pullers of the field) pull and take their places, but
// the pull-off is the competitors': their four, as without the guests; a
// guest further than the last competitor in pulls off too, a fifth.
TEST(Event, AGuestFurtherThanTheFourthCompetitorPullsOff) {
    // Competitors 0 to 6 as in QualifyingFillsUpWithTheBestFromNinetyMetres
    // (in: 100, 100, 95 and 93); guest 7 pulls 94, guest 8 92.
    constexpr std::array<double, 9> kReach = {95.0,  100.0, 89.0, 93.0, 91.0,
                                              100.0, 70.0,  94.0, 92.0};
    const std::vector<int> order = in_order(9);
    std::optional<Event> created =
        Event::create(kRules, sled::testing::reference_params(), order, 2);
    if (!created.has_value()) {
        FAIL() << "the event with guests was refused";
    }
    Event event = *created;
    EXPECT_FALSE(event.guest(6));
    EXPECT_TRUE(event.guest(7));
    EXPECT_TRUE(event.guest(8));
    const std::vector<Pull> pulls = run(event, [&](const Pull& p) {
        return p.kind == PullKind::kPullOff ? 80.0 : kReach[static_cast<std::size_t>(p.puller)];
    });
    std::vector<int> pull_off;
    for (const Pull& p : pulls) {
        if (p.kind == PullKind::kPullOff) {
            pull_off.push_back(p.puller);
        }
    }
    EXPECT_EQ(pull_off, (std::vector<int>{0, 1, 3, 5, 7}))
        << "the competitors' four, and the guest further than their fourth";
}

// A guest's full pull is in, as any full pull, and a guest never takes a
// competitor's place in the pull-off: with both guests in, six pull off.
// In the standings guests are marked and take their places among everyone.
TEST(Event, GuestsTakePlacesButNotCompetitorsPullOffPlaces) {
    constexpr std::array<double, 9> kReach = {95.0,  100.0, 89.0,  93.0, 91.0,
                                              100.0, 70.0,  100.0, 99.0};
    const std::vector<int> order = in_order(9);
    std::optional<Event> created =
        Event::create(kRules, sled::testing::reference_params(), order, 2);
    if (!created.has_value()) {
        FAIL() << "the event with guests was refused";
    }
    Event event = *created;
    const std::vector<Pull> pulls = run(event, [&](const Pull& p) {
        if (p.kind == PullKind::kPullOff) {
            return p.puller == 8 ? 110.0 : 80.0;
        }
        return kReach[static_cast<std::size_t>(p.puller)];
    });
    std::vector<int> pull_off;
    for (const Pull& p : pulls) {
        if (p.kind == PullKind::kPullOff) {
            pull_off.push_back(p.puller);
        }
    }
    EXPECT_EQ(pull_off, (std::vector<int>{0, 1, 3, 5, 7, 8}));
    const std::span<const Standing> standings = event.standings();
    ASSERT_EQ(standings.size(), 9U);
    EXPECT_EQ(standings[0].puller, 8) << "the guest won the pull-off";
    EXPECT_TRUE(standings[0].guest);
    EXPECT_EQ(standings[0].place, 1);
    EXPECT_FALSE(standings[1].guest);
    EXPECT_EQ(standings[1].place, 2);
    EXPECT_EQ(std::ranges::count_if(standings, [](const Standing& s) { return s.guest; }), 2);
}

// Guests are the field's last pullers, fewer than all of them.
TEST(Event, RejectsGuestsWithoutCompetitors) {
    const std::vector<int> order = in_order(3);
    const sled::Params sled = sled::testing::reference_params();
    EXPECT_FALSE(Event::create(kRules, sled, order, 3).has_value());
    EXPECT_FALSE(Event::create(kRules, sled, order, -1).has_value());
    EXPECT_TRUE(Event::create(kRules, sled, order, 2).has_value());
}

// A practice sled steps as the operator steps the competition's sled:
// heavier as for a pull-off (more in the box and more knives, the
// push-down where it was), lighter as after a short test pull (the knives
// out and the push-down later, then, with nothing left there, weight out
// of the box).
TEST(PracticeSled, StepsAsTheOperatorDoes) {
    sled::Params sled = sled::testing::reference_params();
    sled.pull_off_step.box_mass_kg = 500.0;
    sled.knives.count = 1;
    const sled::Params heavier = practice_sled(sled, kRules, 2);
    const sled::Params pull_off = sled::heavier(sled, 2);
    EXPECT_EQ(heavier.box_mass_kg, pull_off.box_mass_kg);
    EXPECT_EQ(heavier.knives.count, pull_off.knives.count);
    EXPECT_EQ(heavier.pushdown_start_m, sled.pushdown_start_m) << "the push-down stays";
    EXPECT_EQ(heavier.box_mass_kg, sled.box_mass_kg + 1000.0);
    const sled::Params lighter = practice_sled(sled, kRules, -1);
    EXPECT_EQ(lighter.box_mass_kg, sled.box_mass_kg) << "the box kept while knives come out";
    EXPECT_EQ(lighter.knives.count, 0);
    EXPECT_DOUBLE_EQ(lighter.pushdown_start_m, sled.pushdown_start_m + kRules.step_m);
    EXPECT_EQ(sled::validate(heavier), std::nullopt);
    EXPECT_EQ(sled::validate(lighter), std::nullopt);
    // With the knives out and the push-down past the furthest distance, a
    // step lighter takes weight out of the box.
    sled::Params bare = sled;
    bare.knives.count = 0;
    bare.pushdown_start_m = kRules.max_distance_m;
    EXPECT_LT(practice_sled(bare, kRules, -1).box_mass_kg, bare.box_mass_kg);
}

// Whether two settings pull alike to the furthest distance (the test's own
// copy of the rule): the same box, knives and push-down, a push-down past
// the furthest distance as none.
bool pull_alike(const sled::Params& a, const sled::Params& b) {
    return a.box_mass_kg == b.box_mass_kg && a.knives.count == b.knives.count &&
           a.knives.depth_m == b.knives.depth_m &&
           std::min(a.pushdown_start_m, kRules.max_distance_m) ==
               std::min(b.pushdown_start_m, kRules.max_distance_m);
}

// The practice steps reach as far as a step still changes the sled, and
// no further: past either end every step pulls alike, within the most.
TEST(PracticeSled, StepsAsFarAsTheyChangeTheSled) {
    sled::Params sled = sled::testing::reference_params();
    sled.pull_off_step.box_mass_kg = 500.0;
    sled.knives.count = 1;
    const PracticeSteps range = practice_steps(sled, kRules);
    EXPECT_LT(range.lightest, 0);
    EXPECT_GT(range.heaviest, 0);
    EXPECT_FALSE(pull_alike(practice_sled(sled, kRules, range.heaviest),
                            practice_sled(sled, kRules, range.heaviest - 1)));
    EXPECT_FALSE(pull_alike(practice_sled(sled, kRules, range.lightest),
                            practice_sled(sled, kRules, range.lightest + 1)));
    for (int step = range.heaviest; step < kMostPracticeSteps; ++step) {
        EXPECT_TRUE(
            pull_alike(practice_sled(sled, kRules, step), practice_sled(sled, kRules, step + 1)))
            << step;
    }
    for (int step = range.lightest; step > -kMostPracticeSteps; --step) {
        EXPECT_TRUE(
            pull_alike(practice_sled(sled, kRules, step), practice_sled(sled, kRules, step - 1)))
            << step;
    }
    // A sled with its box full and every knife in is made heavier by deeper
    // knives, until they are at their deepest too.
    sled::Params full = sled;
    full.box_mass_kg = full.box_max_mass_kg;
    full.knives.count = sled::kMaxKnives;
    EXPECT_GT(practice_steps(full, kRules).heaviest, 0);
    full.knives.depth_m = sled::kMaxKnifeDepth_m;
    EXPECT_EQ(practice_steps(full, kRules).heaviest, 0);
}

}  // namespace
}  // namespace tp::event
