#include "tp/core/collision/collision.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <numbers>

namespace tp::collision {
namespace {

constexpr double kTolerance = 1e-12;

TEST(Collision, ApartOrTouchingIsNoContact) {
    const Box fence = box_of({.length_m = 100.0, .width_m = 1.0});
    EXPECT_FALSE(contact(box_of({.y_m = 3.0, .length_m = 4.0, .width_m = 2.0}), fence));
    EXPECT_FALSE(contact(box_of({.y_m = 1.5, .length_m = 4.0, .width_m = 2.0}), fence))
        << "touching";
    // Turned by 45°, its corner past where its side was.
    EXPECT_TRUE(contact(
        box_of(
            {.y_m = 1.5, .heading_rad = std::numbers::pi / 4.0, .length_m = 4.0, .width_m = 2.0}),
        fence));
    EXPECT_FALSE(contact(box_of({.x_m = 53.0, .length_m = 4.0, .width_m = 2.0}), fence))
        << "past the fence's end";
}

// The way out is the shortest one, from either side, and they push on each
// other in the middle of where they overlap.
TEST(Collision, TheWayOutIsTheShortest) {
    const Box fence = box_of({.length_m = 100.0, .width_m = 1.0});
    for (const double side : {-1.0, 1.0}) {
        const auto found = contact(
            box_of({.x_m = 10.0, .y_m = side * 1.4, .length_m = 4.0, .width_m = 2.0}), fence);
        ASSERT_TRUE(found);
        const Contact at = found.value_or(Contact{});
        EXPECT_NEAR(at.normal_x, 0.0, kTolerance);
        EXPECT_NEAR(at.normal_y, side, kTolerance);
        EXPECT_NEAR(at.depth_m, 0.1, kTolerance);
        EXPECT_NEAR(at.x_m, 10.0, kTolerance);
        EXPECT_NEAR(at.y_m, side * 0.45, kTolerance);
    }
}

// Half past the fence's end, only the half beside it is pushed on.
TEST(Collision, PushesWhereTheyOverlap) {
    const Box fence = box_of({.length_m = 100.0, .width_m = 1.0});
    const auto found =
        contact(box_of({.x_m = 50.0, .y_m = 1.4, .length_m = 4.0, .width_m = 2.0}), fence);
    ASSERT_TRUE(found);
    EXPECT_NEAR(found.value_or(Contact{}).x_m, 49.0, kTolerance);
}

// Moved out by its depth along the way out, however it is turned, a box
// only touches.
TEST(Collision, TheWayOutClearsTheContact) {
    const Box other =
        box_of({.x_m = 1.0, .y_m = -2.0, .heading_rad = 0.4, .length_m = 12.0, .width_m = 2.5});
    constexpr double kJustOver = 1.0 + 1e-9;
    int contacts = 0;
    for (int turn = -8; turn <= 8; ++turn) {
        for (int along = -8; along <= 8; ++along) {
            Box box = box_of({.x_m = static_cast<double>(along),
                              .y_m = 0.5,
                              .heading_rad = turn * std::numbers::pi / 8.0,
                              .length_m = 3.7,
                              .width_m = 2.3});
            const auto found = contact(box, other);
            if (!found) {
                continue;
            }
            ++contacts;
            EXPECT_NEAR(std::hypot(found->normal_x, found->normal_y), 1.0, 1e-9);
            box.x_m += kJustOver * found->depth_m * found->normal_x;
            box.y_m += kJustOver * found->depth_m * found->normal_y;
            const auto left = contact(box, other);
            EXPECT_TRUE(!left || left->depth_m < 1e-9) << turn << ' ' << along;
        }
    }
    EXPECT_GT(contacts, 50);
}

TEST(Collision, RefusesNonsense) {
    Solids solids;
    EXPECT_TRUE(valid(solids)) << "none";
    solids.count = 1;
    EXPECT_FALSE(valid(solids)) << "no sides";
    solids.at[0] = {.length_m = 1.0, .width_m = 1.0};
    EXPECT_TRUE(valid(solids));
    solids.at[0].x_m = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(valid(solids));
    solids.at[0] = {.heading_rad = 4.0, .length_m = 1.0, .width_m = 1.0};
    EXPECT_FALSE(valid(solids)) << "past half a turn";
    solids.count = kMaxSolids + 1;
    EXPECT_FALSE(valid(solids)) << "too many";
}

}  // namespace
}  // namespace tp::collision
