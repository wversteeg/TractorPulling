#include "tp/core/terrain/terrain.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace tp::terrain {

namespace {

double rounding_m(double flank_m) noexcept {
    return std::min(kRounding_m, 0.5 * flank_m);
}

// How far up a flank `flank_m` long a place is, 0 at its foot to 1 at its
// top, and how that changes with `beyond_m`, the way down it from the top.
struct Share {
    double up = 0.0;
    double per_m = 0.0;
};

Share flank(double beyond_m, double flank_m) noexcept {
    const double round_m = rounding_m(flank_m);
    const double left_m = flank_m - beyond_m;
    if (left_m <= -round_m) {
        return {};
    }
    if (left_m < round_m) {
        const double in_m = left_m + round_m;
        return {.up = in_m * in_m / (4.0 * round_m * flank_m),
                .per_m = -in_m / (2.0 * round_m * flank_m)};
    }
    return {.up = left_m / flank_m, .per_m = -1.0 / flank_m};
}

// Over the ridge itself, both flanks met in a rounded top.
Share ridge(double from_ridge_m, double flank_m) noexcept {
    const double round_m = rounding_m(flank_m);
    if (from_ridge_m >= round_m) {
        return flank(from_ridge_m, flank_m);
    }
    return {
        .up = 1.0 - (from_ridge_m * from_ridge_m + round_m * round_m) / (2.0 * round_m * flank_m),
        .per_m = -from_ridge_m / (round_m * flank_m)};
}

}  // namespace

bool valid(const Mound& mound) noexcept {
    const std::array numbers{mound.x_m,          mound.y_m,         mound.heading.sin,
                             mound.heading.cos,  mound.height_m,    mound.half_length_m,
                             mound.half_width_m, mound.end_length_m};
    if (!std::all_of(numbers.begin(), numbers.end(), [](double v) { return std::isfinite(v); })) {
        return false;
    }
    if (mound.height_m == 0.0) {
        return true;
    }
    return mound.height_m > 0.0 && mound.half_width_m >= 0.0 &&
           mound.height_m <= kMaxSlope * mound.half_length_m &&
           mound.height_m <= kMaxSlope * mound.end_length_m;
}

Spot spot(const Mound& mound, double x_m, double y_m) noexcept {
    if (mound.height_m <= 0.0) {
        return {};
    }
    const double dx_m = x_m - mound.x_m;
    const double dy_m = y_m - mound.y_m;
    const double along_m = dx_m * mound.heading.cos + dy_m * mound.heading.sin;
    const double across_m = dy_m * mound.heading.cos - dx_m * mound.heading.sin;
    const Share over = ridge(std::abs(along_m), mound.half_length_m);
    const double past_end_m = std::abs(across_m) - mound.half_width_m;
    const Share end =
        past_end_m > 0.0 ? flank(past_end_m, mound.end_length_m) : Share{.up = 1.0, .per_m = 0.0};
    // The lower of the two slopes it lies under, as a heap with its ends
    // sloping down has it.
    if (over.up <= end.up) {
        const double down =
            along_m < 0.0 ? -mound.height_m * over.per_m : mound.height_m * over.per_m;
        return {.height_m = mound.height_m * over.up,
                .slope_x = down * mound.heading.cos,
                .slope_y = down * mound.heading.sin};
    }
    const double down = across_m < 0.0 ? -mound.height_m * end.per_m : mound.height_m * end.per_m;
    return {.height_m = mound.height_m * end.up,
            .slope_x = -down * mound.heading.sin,
            .slope_y = down * mound.heading.cos};
}

double reach_m(const Mound& mound) noexcept {
    // The corner of its outline, without a square root: never too short.
    return mound.half_length_m + mound.half_width_m + mound.end_length_m + 2.0 * kRounding_m;
}

}  // namespace tp::terrain
