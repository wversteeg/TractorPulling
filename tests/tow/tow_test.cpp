#include "tp/core/tow/tow.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

namespace tp::tow {
namespace {

constexpr double kDt_s = 0.001;
constexpr double kPi = std::numbers::pi;
constexpr double kNose_m = 3.4;
// The game's bays: beside the lane on its right, square to it or slanting.
constexpr Site kSite{.wait_x_m = 135.0,
                     .wait_out_m = 11.5,
                     .half_lane_m = 6.0,
                     .bay = {.x_m = -12.0, .y_m = -14.0, .heading_rad = kPi / 2.0}};
constexpr Site kSlanting{.wait_x_m = 135.0,
                         .wait_out_m = 11.5,
                         .half_lane_m = 6.0,
                         .bay = {.x_m = -13.0, .y_m = -13.5, .heading_rad = kPi / 3.0}};
constexpr Site kOnTheLeft{.wait_x_m = 135.0,
                          .wait_out_m = 11.5,
                          .half_lane_m = 6.0,
                          .bay = {.x_m = -12.0, .y_m = 14.0, .heading_rad = -kPi / 2.0}};

Pose frame_end(const State& state) {
    return {.x_m = state.pickup.x_m - kPoleReach_m * std::cos(state.pickup.heading_rad),
            .y_m = state.pickup.y_m - kPoleReach_m * std::sin(state.pickup.heading_rad)};
}

double nose_gap_m(const State& state, const Pose& puller) {
    const Pose frame = frame_end(state);
    return std::hypot(puller.x_m + kNose_m * std::cos(puller.heading_rad) - frame.x_m,
                      puller.y_m + kNose_m * std::sin(puller.heading_rad) - frame.y_m);
}

State sent(const Site& site, const Pose& puller) {
    State state;
    send(state, site, puller, kNose_m);
    return state;
}

struct Towing {
    State state;
    Towed puller;
    double seconds = 0.0;
    double widest_gap_m = 0.0;
    double hardest_jolt_m_s = 0.0;
    double sharpest_fold_rad = 0.0;
    // The furthest a corner of the pickup got out past the chalk line, along
    // the track.
    double furthest_out_m = 0.0;
};

Towing tow(const Site& site, const Pose& puller) {
    Towing run{.state = sent(site, puller), .puller = {.pose = puller}};
    const double side = site.bay.y_m < 0.0 ? -1.0 : 1.0;
    for (int i = 0; i < 300000 && run.state.phase != Phase::kDone; ++i) {
        const double before_m_s = run.state.speed_m_s;
        step(run.state, site, run.puller, kNose_m, kDt_s);
        run.seconds += kDt_s;
        run.hardest_jolt_m_s =
            std::max(run.hardest_jolt_m_s, std::abs(run.state.speed_m_s - before_m_s));
        if (run.state.phase == Phase::kTowing) {
            run.widest_gap_m = std::max(run.widest_gap_m, nose_gap_m(run.state, run.puller.pose));
            run.sharpest_fold_rad = std::max(
                run.sharpest_fold_rad,
                std::abs(std::remainder(run.state.pickup.heading_rad - run.puller.pose.heading_rad,
                                        2.0 * kPi)));
            if (run.state.pickup.x_m > 0.0) {
                const Pose& at = run.state.pickup;
                const double ahead_m = side * std::sin(at.heading_rad);
                run.furthest_out_m = std::max(
                    run.furthest_out_m, side * at.y_m - site.half_lane_m +
                                            std::max(kLength_m * ahead_m, -kTail_m * ahead_m) +
                                            kHalfWidth_m * std::abs(std::cos(at.heading_rad)));
            }
        }
    }
    return run;
}

const std::vector<Pose>& standing_places() {
    static const std::vector<Pose> kPlaces{
        {.x_m = 70.0},
        {.x_m = 20.0, .y_m = 4.0},
        {.x_m = 118.0, .y_m = -4.5, .heading_rad = -0.2},
        {.x_m = 95.0, .y_m = 3.0, .heading_rad = 0.4},
        {.x_m = 60.0, .y_m = -8.0, .heading_rad = -0.6},
        {.x_m = 60.0, .y_m = 1.0, .heading_rad = 3.0},
    };
    return kPlaces;
}

TEST(Tow, WaitsOnTheBaysSide) {
    const Pose right = waiting_place(kSite);
    EXPECT_EQ(right.x_m, kSite.wait_x_m);
    EXPECT_LT(right.y_m, -kSite.half_lane_m);
    EXPECT_GT(waiting_place(kOnTheLeft).y_m, kOnTheLeft.half_lane_m);
}

TEST(Tow, BacksUpToTheNose) {
    for (const Pose& puller : standing_places()) {
        State state = sent(kSite, puller);
        Towed towed{.pose = puller};
        for (int i = 0; i < 100000 && state.phase == Phase::kFetching; ++i) {
            step(state, kSite, towed, kNose_m, kDt_s);
        }
        EXPECT_EQ(state.phase, Phase::kRaising);
        EXPECT_NEAR(nose_gap_m(state, puller), 0.0, 1e-4) << puller.x_m;
        EXPECT_NEAR(std::remainder(state.pickup.heading_rad - puller.heading_rad, 2.0 * kPi), 0.0,
                    1e-9);
        EXPECT_EQ(towed.pose.x_m, puller.x_m) << "the puller stands";
    }
}

// Called while the puller still creeps to its stop, the pickup is beside
// the lane by then, never in it, and sooner at the nose than from its
// waiting place; it turns in on the move without a jolt.
TEST(Tow, ComesBesideTheLaneWhileThePullerStillMoves) {
    constexpr double kStops_m = 70.0;
    constexpr double kCreep_m_s = 1.0;
    constexpr int kCreepSteps = 12000;
    State state;
    Towed puller{.pose = {.x_m = kStops_m - kCreep_m_s * kDt_s * kCreepSteps}};
    const Pose waiting = waiting_place(kSite);
    for (int i = 0; i < kCreepSteps; ++i) {
        puller.pose.x_m += kCreep_m_s * kDt_s;
        come(state, kSite, puller.pose, kNose_m, kDt_s);
        ASSERT_EQ(state.phase, Phase::kComing);
        ASSERT_EQ(state.pickup.y_m, waiting.y_m);
        ASSERT_LE(state.pickup.x_m, waiting.x_m);
        ASSERT_GT(state.pickup.x_m, puller.pose.x_m + kNose_m);
    }
    const auto fetch_s = [&](State from) {
        int steps = 0;
        double before_m_s = from.speed_m_s;
        send(from, kSite, puller.pose, kNose_m);
        for (; from.phase == Phase::kFetching && steps < 100000; ++steps) {
            step(from, kSite, puller, kNose_m, kDt_s);
            EXPECT_LT(std::abs(from.speed_m_s - before_m_s), 0.005);
            before_m_s = from.speed_m_s;
        }
        EXPECT_NEAR(nose_gap_m(from, puller.pose), 0.0, 1e-4);
        return steps * kDt_s;
    };
    EXPECT_LT(fetch_s(state), fetch_s(State{}) - 8.0);
    // Rolling the other way as it is sent, it brakes first.
    state.speed_m_s = 2.0;
    fetch_s(state);
}

// Sent for a puller that stopped sooner than expected, the pickup rolling
// up at full speed brakes no harder than it can, however short the room is,
// and still ends at the nose, standing.
TEST(Tow, SentWhileStillRollingItBrakesNoHarderThanItCan) {
    constexpr Pose kFar{.x_m = 40.0};
    for (int x_m = 90; x_m <= 125; ++x_m) {
        const Pose stopped{.x_m = static_cast<double>(x_m)};
        State state;
        while (std::abs(state.speed_m_s) < kStraight_m_s - 0.01) {
            come(state, kSite, kFar, kNose_m, kDt_s);
        }
        send(state, kSite, stopped, kNose_m);
        Towed puller{.pose = stopped};
        double hardest_m_s = 0.0;
        for (int i = 0; i < 100000 && state.phase == Phase::kFetching; ++i) {
            const double before_m_s = state.speed_m_s;
            step(state, kSite, puller, kNose_m, kDt_s);
            hardest_m_s = std::max(hardest_m_s, std::abs(state.speed_m_s - before_m_s));
        }
        EXPECT_LE(hardest_m_s, kHardestBraking_m_s2 * kDt_s + 5e-3) << "stopped at " << x_m;
        EXPECT_EQ(state.phase, Phase::kRaising);
        EXPECT_NEAR(nose_gap_m(state, stopped), 0.0, 1e-3) << "stopped at " << x_m;
    }
}

// Everything the next step depends on is in the hash.
TEST(Tow, TheHashCoversTheRouteAndTheArc) {
    const auto hash_of = [](const State& state) {
        hash::Fnv1a hash;
        hash_append(hash, state);
        return hash.value();
    };
    const State state = sent(kSite, {.x_m = 60.0});
    State bent = state;
    bent.curvature_per_m += 0.01;
    EXPECT_NE(hash_of(bent), hash_of(state));
    State longer = state;
    longer.route.legs.front().length_m += 0.01;
    EXPECT_NE(hash_of(longer), hash_of(state));
    State shorter = state;
    --shorter.route.count;
    EXPECT_NE(hash_of(shorter), hash_of(state));
}

TEST(Tow, SetsThePullerDownInItsBay) {
    for (const Site& site : {kSite, kSlanting, kOnTheLeft}) {
        for (const Pose& puller : standing_places()) {
            const Towing run = tow(site, puller);
            ASSERT_EQ(run.state.phase, Phase::kDone);
            EXPECT_NEAR(run.puller.pose.x_m, site.bay.x_m, 0.8) << puller.x_m;
            EXPECT_NEAR(run.puller.pose.y_m, site.bay.y_m, 0.8) << puller.x_m;
            EXPECT_NEAR(
                std::remainder(run.puller.pose.heading_rad - site.bay.heading_rad - kPi, 2.0 * kPi),
                0.0, 0.25)
                << "its tail to the lane";
            EXPECT_EQ(run.state.raised, 0.0);
            EXPECT_LT(run.seconds, 120.0);
        }
    }
}

// Where there is room for it before the pile (room_m), no corner of the
// pickup gets onto it, turning in to the nose or out again; turned to the
// return lane, the puller may stand closer.
TEST(Tow, KeepsOffThePile) {
    Site site = kSite;
    site.pile_from_x_m = 130.0;
    int fetched = 0;
    for (const double y_m : {-4.0, 0.0, 4.0}) {
        for (const double heading_rad : {-1.4, -0.8, -0.3, 0.0, 0.3}) {
            for (int x_m = 126; x_m > 100; --x_m) {
                const Pose puller{
                    .x_m = static_cast<double>(x_m), .y_m = y_m, .heading_rad = heading_rad};
                if (room_m(site, puller, kNose_m) < 0.0) {
                    continue;
                }
                ++fetched;
                Towing run{.state = sent(site, puller), .puller = {.pose = puller}};
                double furthest_m = 0.0;
                bool beside = true;
                for (int i = 0; i < 300000 && run.state.phase != Phase::kDone; ++i) {
                    step(run.state, site, run.puller, kNose_m, kDt_s);
                    const Pose& at = run.state.pickup;
                    // Up along the pile to begin with, clear of its foot.
                    beside = beside && at.y_m == -site.wait_out_m;
                    if (!beside) {
                        const double along = std::cos(at.heading_rad);
                        const double body_m = std::max(kLength_m * along, -kTail_m * along) +
                                              kHalfWidth_m * std::abs(std::sin(at.heading_rad));
                        furthest_m =
                            std::max({furthest_m, at.x_m + body_m, at.x_m - kPoleReach_m * along});
                    }
                }
                EXPECT_EQ(run.state.phase, Phase::kDone);
                EXPECT_LT(furthest_m, site.pile_from_x_m + 0.1) << x_m << ' ' << heading_rad;
                break;
            }
        }
    }
    EXPECT_EQ(fetched, 15);
    const auto room = [&](double heading_rad) {
        return room_m(site, {.x_m = 118.0, .heading_rad = heading_rad}, kNose_m);
    };
    EXPECT_LT(room(0.0), 0.0);
    EXPECT_GT(room(-0.8), room(0.0) + 3.0);
    EXPECT_GT(room_m(kSite, {.x_m = 118.0}, kNose_m), 1e6) << "no pile";
}

// Backing off with the nose turning to the return lane, wherever across the
// middle of the lane it starts, the room only grows.
TEST(Tow, BackingOffTurningTheNoseOnlyMakesRoom) {
    constexpr double kBacksRound_m = 6.0;
    constexpr double kStep_m = 0.1;
    Site site = kSite;
    site.pile_from_x_m = 130.0;
    for (const double y_m : {-3.0, -1.0, 0.0, 2.0}) {
        Pose puller{.x_m = 122.0, .y_m = y_m};
        double before_m = room_m(site, puller, kNose_m);
        while (puller.heading_rad > -0.8) {
            puller.x_m -= kStep_m * std::cos(puller.heading_rad);
            puller.y_m -= kStep_m * std::sin(puller.heading_rad);
            puller.heading_rad -= kStep_m / kBacksRound_m;
            const double now_m = room_m(site, puller, kNose_m);
            EXPECT_GT(now_m, before_m - 0.05) << y_m << ' ' << puller.heading_rad;
            before_m = now_m;
        }
        EXPECT_GT(before_m, 0.0) << y_m;
    }
}

// The way home stays off the bales, and the puller stays on the frame
// without folding against it or a jolt.
TEST(Tow, TowsSmoothlyAlongTheReturnLane) {
    // The game's distance boards, out from the chalk line (venue_view.gd).
    constexpr double kBoards_m = 11.75;
    for (const Pose& puller : standing_places()) {
        const Towing run = tow(kSite, puller);
        EXPECT_LT(run.widest_gap_m, 1e-6);
        EXPECT_LT(run.sharpest_fold_rad, 1.2);
        EXPECT_LT(run.hardest_jolt_m_s, 0.005);
        if (std::abs(puller.y_m) <= kSite.half_lane_m) {
            EXPECT_LT(run.furthest_out_m, kBoards_m - 0.3) << puller.x_m;
        }
    }
}

// The puller's rear wheels roll where it points, not sideways.
TEST(Tow, ThePullerTrailsOnItsRearWheels) {
    const Pose from{.x_m = 70.0};
    State state = sent(kSite, from);
    Towed puller{.pose = from};
    while (state.phase != Phase::kTowing) {
        step(state, kSite, puller, kNose_m, kDt_s);
    }
    while (state.phase == Phase::kTowing) {
        const Pose before = puller.pose;
        step(state, kSite, puller, kNose_m, kDt_s);
        const double sideways_m = (puller.pose.y_m - before.y_m) * std::cos(before.heading_rad) -
                                  (puller.pose.x_m - before.x_m) * std::sin(before.heading_rad);
        ASSERT_NEAR(sideways_m / kDt_s, 0.0, 2e-3);
    }
}

// A bay along the track is driven into straight; one further down the
// track than the puller got is reached too.
TEST(Tow, ReachesABayAlongOrFurtherDownTheTrack) {
    const Site along{.wait_x_m = 135.0,
                     .wait_out_m = 11.5,
                     .half_lane_m = 6.0,
                     .bay = {.x_m = -15.0, .y_m = -10.0}};
    Site further = kSite;
    further.bay.x_m = 118.0;
    for (const Site& site : {along, further}) {
        const Towing run = tow(site, {.x_m = 40.0});
        ASSERT_EQ(run.state.phase, Phase::kDone);
        EXPECT_NEAR(run.puller.pose.x_m, site.bay.x_m, 0.8);
        EXPECT_NEAR(run.puller.pose.y_m, site.bay.y_m, 0.8);
    }
}

}  // namespace
}  // namespace tp::tow
