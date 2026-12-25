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
    return {.x_m = state.pickup.x_m - kFrameReach_m * std::cos(state.pickup.heading_rad),
            .y_m = state.pickup.y_m - kFrameReach_m * std::sin(state.pickup.heading_rad)};
}

double nose_gap_m(const State& state, const Pose& puller) {
    const Pose frame = frame_end(state);
    return std::hypot(puller.x_m + kNose_m * std::cos(puller.heading_rad) - frame.x_m,
                      puller.y_m + kNose_m * std::sin(puller.heading_rad) - frame.y_m);
}

struct Towing {
    State state;
    Towed puller;
    double seconds = 0.0;
    double widest_gap_m = 0.0;
    double hardest_jolt_m_s = 0.0;
    double sharpest_fold_rad = 0.0;
    // The furthest the pickup got out past the return lane's middle.
    double furthest_out_m = 0.0;
};

Towing tow(const Site& site, const Pose& puller) {
    Towing run{.state = send(site, puller, kNose_m), .puller = {.pose = puller}};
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
                run.furthest_out_m =
                    std::max(run.furthest_out_m, side * run.state.pickup.y_m - site.half_lane_m);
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
        State state = send(kSite, puller, kNose_m);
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

// The way home stays off the fence, and the puller stays on the frame
// without folding against it or a jolt.
TEST(Tow, TowsSmoothlyAlongTheReturnLane) {
    constexpr double kFence_m = 6.0;
    constexpr double kHalfWidth_m = 1.3;
    for (const Pose& puller : standing_places()) {
        const Towing run = tow(kSite, puller);
        EXPECT_LT(run.widest_gap_m, 1e-6);
        EXPECT_LT(run.sharpest_fold_rad, 1.2);
        EXPECT_LT(run.hardest_jolt_m_s, 0.005);
        if (std::abs(puller.y_m) <= kSite.half_lane_m) {
            EXPECT_LT(run.furthest_out_m, kFence_m - kHalfWidth_m) << puller.x_m;
        }
    }
}

// The puller's rear wheels roll where it points, not sideways.
TEST(Tow, ThePullerTrailsOnItsRearWheels) {
    const Pose from{.x_m = 70.0};
    State state = send(kSite, from, kNose_m);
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
