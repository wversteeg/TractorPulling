#include "tp/core/terrain/terrain.hpp"

#include "tp/core/math/trig.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

namespace tp::terrain {
namespace {

Mound pile() {
    return {.x_m = 10.0,
            .y_m = -2.0,
            .heading = math::sin_cos_any(0.7),
            .height_m = 2.6,
            .half_length_m = 5.0,
            .half_width_m = 4.0,
            .end_length_m = 4.0};
}

// `along_m` over the mound's ridge and `across_m` to its left.
Spot at(const Mound& mound, double along_m, double across_m) {
    return spot(mound, mound.x_m + along_m * mound.heading.cos - across_m * mound.heading.sin,
                mound.y_m + along_m * mound.heading.sin + across_m * mound.heading.cos);
}

TEST(Terrain, NoMoundIsFlat) {
    EXPECT_TRUE(valid(Mound{}));
    const Spot flat = spot(Mound{}, 0.0, 0.0);
    EXPECT_EQ(flat.height_m, 0.0);
    EXPECT_EQ(flat.slope_x, 0.0);
    EXPECT_EQ(flat.slope_y, 0.0);
}

TEST(Terrain, AWallOrNonsenseIsRefused) {
    Mound steep = pile();
    steep.half_length_m = 2.0;
    EXPECT_FALSE(valid(steep));
    Mound cliff = pile();
    cliff.end_length_m = 0.0;
    EXPECT_FALSE(valid(cliff));
    Mound hole = pile();
    hole.height_m = -1.0;
    EXPECT_FALSE(valid(hole));
    Mound nowhere = pile();
    nowhere.x_m = std::numeric_limits<double>::quiet_NaN();
    EXPECT_FALSE(valid(nowhere));
    EXPECT_TRUE(valid(pile()));
}

TEST(Terrain, AMoundRisesEvenlyToItsRidge) {
    const Mound mound = pile();
    EXPECT_NEAR(at(mound, 2.5, 0.0).height_m, 1.3, 1e-12);
    EXPECT_NEAR(at(mound, -2.5, 3.0).height_m, 1.3, 1e-12);
    // The ends slope down too.
    EXPECT_NEAR(at(mound, 0.0, 6.0).height_m, 1.3, 1e-12);
    // Rounded off at the top, by less than a tire's bridging would show.
    const double top_m = at(mound, 0.0, 0.0).height_m;
    EXPECT_LT(top_m, mound.height_m);
    EXPECT_GT(top_m, 0.95 * mound.height_m);
    EXPECT_EQ(at(mound, 6.0, 0.0).height_m, 0.0);
    EXPECT_EQ(at(mound, 0.0, 9.0).height_m, 0.0);
}

TEST(Terrain, TheSlopeIsHowTheHeightChanges) {
    const Mound mound = pile();
    constexpr double kStep_m = 1e-6;
    for (int i = 0; i < 44; ++i) {
        const double x_m = 2.0 + 0.37 * i;
        for (int j = 0; j < 44; ++j) {
            const double y_m = -11.0 + 0.41 * j;
            const Spot here = spot(mound, x_m, y_m);
            const Spot back_x = spot(mound, x_m - kStep_m, y_m);
            const Spot on_x = spot(mound, x_m + kStep_m, y_m);
            const Spot back_y = spot(mound, x_m, y_m - kStep_m);
            const Spot on_y = spot(mound, x_m, y_m + kStep_m);
            EXPECT_NEAR(here.slope_x, (on_x.height_m - back_x.height_m) / (2.0 * kStep_m), 1e-4);
            EXPECT_NEAR(here.slope_y, (on_y.height_m - back_y.height_m) / (2.0 * kStep_m), 1e-4);
        }
    }
}

TEST(Terrain, ItIsFlatPastItsReach) {
    const Mound mound = pile();
    for (int i = 0; i < 64; ++i) {
        const math::SinCos way = math::sin_cos_any((i - 32) * 0.098);
        const double reach = reach_m(mound);
        EXPECT_EQ(spot(mound, mound.x_m + reach * way.cos, mound.y_m + reach * way.sin).height_m,
                  0.0);
    }
}

}  // namespace
}  // namespace tp::terrain
