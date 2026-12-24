#pragma once

#include "tp/core/math/trig.hpp"

#include <array>
#include <cstddef>
#include <optional>

namespace tp::collision {

/// Something solid standing on the ground, as seen from above: a rectangle,
/// its middle at x down the track from the start line and y to the left of
/// the centre line [m], turned from the track's direction (positive to the
/// left) [rad], this long along itself and this wide across [m].
struct Solid {
    double x_m = 0.0;
    double y_m = 0.0;
    double heading_rad = 0.0;
    double length_m = 0.0;
    double width_m = 0.0;
};

/// What stands round the track at most: its fences and banks, and the
/// parked tractors.
inline constexpr std::size_t kMaxSolids = 8;

/// The solid things round a track, the first `count` of them; none by
/// default.
struct Solids {
    std::array<Solid, kMaxSolids> at{};
    std::size_t count = 0;
};

/// No more than kMaxSolids, each finite, its heading within ±π and its
/// sides longer than nothing.
[[nodiscard]] bool valid(const Solids& solids) noexcept;

/// A solid's outline ready for contact(): its heading's sine and cosine and
/// its half sides worked out.
struct Box {
    double x_m = 0.0;
    double y_m = 0.0;
    math::SinCos heading{.sin = 0.0, .cos = 1.0};
    double half_length_m = 0.0;
    double half_width_m = 0.0;
};

[[nodiscard]] Box box_of(const Solid& solid) noexcept;

/// Where two outlines overlap: the way out for the first (a unit vector,
/// away from the second), how far that is, and the middle of the overlap,
/// where they push on each other.
struct Contact {
    double normal_x = 0.0;
    double normal_y = 0.0;
    double depth_m = 0.0;
    double x_m = 0.0;
    double y_m = 0.0;
};

/// The contact of `box` with `other`; nothing while they are apart or only
/// touch. The way out is the shortest one, square to a side of either
/// (the separating axis test).
[[nodiscard]] std::optional<Contact> contact(const Box& box, const Box& other) noexcept;

}  // namespace tp::collision
