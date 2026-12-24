#pragma once

#include "tp/core/math/trig.hpp"

namespace tp::terrain {

/// A heap of soil on the flat ground that a tractor can drive over: a ridge
/// across its line, sloping down evenly to a foot before and behind it and
/// at both ends. Its edges are rounded, as a tire feels them: it bridges a
/// foot and rolls over a crest. Lengths in m; no height is no mound.
struct Mound {
    /// Its middle.
    double x_m = 0.0;
    double y_m = 0.0;
    /// The way over it; the ridge runs across this.
    math::SinCos heading{.sin = 0.0, .cos = 1.0};
    double height_m = 0.0;
    /// From the ridge to the foot, before and behind it.
    double half_length_m = 0.0;
    /// From the middle to where the ridge starts to slope down at its ends,
    /// and how far from there to the foot.
    double half_width_m = 0.0;
    double end_length_m = 0.0;
};

/// Flat, or finite with a height and slopes to it: nothing steeper than
/// kMaxSlope.
[[nodiscard]] bool valid(const Mound& mound) noexcept;

/// Steeper than this is a wall, not ground to drive over: rise over run.
inline constexpr double kMaxSlope = 1.0;

/// A mound's edges are rounded over this far either side of them, or half a
/// shorter flank [m]: about what a tractor's tire bridges.
inline constexpr double kRounding_m = 0.4;

/// The ground at one place: how high it is above the flat, and how much it
/// rises per metre along x and y.
struct Spot {
    double height_m = 0.0;
    double slope_x = 0.0;
    double slope_y = 0.0;
};

[[nodiscard]] Spot spot(const Mound& mound, double x_m, double y_m) noexcept;

/// The flat ground round the mound starts within this distance of its
/// middle, whichever way [m].
[[nodiscard]] double reach_m(const Mound& mound) noexcept;

}  // namespace tp::terrain
