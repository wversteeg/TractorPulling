#include "tp/core/collision/collision.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <span>

namespace tp::collision {

namespace {

struct Point {
    double x_m = 0.0;
    double y_m = 0.0;
};

// Each of a rectangle's four sides can cut one corner off the other and
// leave two: eight corners at most.
constexpr std::size_t kMaxCorners = 8;

struct Polygon {
    std::array<Point, kMaxCorners> corners{};
    std::size_t count = 0;

    void add(Point corner) noexcept {
        if (count < corners.size()) {
            corners[count] = corner;
            ++count;
        }
    }
    [[nodiscard]] std::span<const Point> all() const noexcept { return {corners.data(), count}; }
};

Polygon corners_of(const Box& box) noexcept {
    const double along_x_m = box.half_length_m * box.heading.cos;
    const double along_y_m = box.half_length_m * box.heading.sin;
    const double across_x_m = -box.half_width_m * box.heading.sin;
    const double across_y_m = box.half_width_m * box.heading.cos;
    Polygon out;
    out.add({box.x_m + along_x_m + across_x_m, box.y_m + along_y_m + across_y_m});
    out.add({box.x_m - along_x_m + across_x_m, box.y_m - along_y_m + across_y_m});
    out.add({box.x_m - along_x_m - across_x_m, box.y_m - along_y_m - across_y_m});
    out.add({box.x_m + along_x_m - across_x_m, box.y_m + along_y_m - across_y_m});
    return out;
}

// Half of how far `box` reaches along the unit vector (x, y).
double half_reach_m(const Box& box, double x, double y) noexcept {
    return box.half_length_m * std::abs(box.heading.cos * x + box.heading.sin * y) +
           box.half_width_m * std::abs(box.heading.cos * y - box.heading.sin * x);
}

// What of `polygon` lies within `limit_m` along the unit vector (x, y).
Polygon clipped(const Polygon& polygon, double x, double y, double limit_m) noexcept {
    Polygon out;
    for (std::size_t i = 0; i < polygon.count; ++i) {
        const Point& from = polygon.corners[i];
        const Point& to = polygon.corners[(i + 1) % polygon.count];
        const double from_in_m = limit_m - (from.x_m * x + from.y_m * y);
        const double to_in_m = limit_m - (to.x_m * x + to.y_m * y);
        if (from_in_m >= 0.0) {
            out.add(from);
        }
        if ((from_in_m >= 0.0) != (to_in_m >= 0.0)) {
            const double share = from_in_m / (from_in_m - to_in_m);
            out.add(
                {from.x_m + share * (to.x_m - from.x_m), from.y_m + share * (to.y_m - from.y_m)});
        }
    }
    return out;
}

// The middle of the overlap's corners: with two sides flat against each
// other the middle of where they touch, so a push there does not turn them.
Point middle_of_overlap(const Box& box, const Box& other) noexcept {
    const double cos = other.heading.cos;
    const double sin = other.heading.sin;
    const double along_m = other.x_m * cos + other.y_m * sin;
    const double across_m = other.y_m * cos - other.x_m * sin;
    Polygon overlap = corners_of(box);
    overlap = clipped(overlap, cos, sin, along_m + other.half_length_m);
    overlap = clipped(overlap, -cos, -sin, other.half_length_m - along_m);
    overlap = clipped(overlap, -sin, cos, across_m + other.half_width_m);
    overlap = clipped(overlap, sin, -cos, other.half_width_m - across_m);
    if (overlap.count == 0) {
        // A sliver rounded away.
        return {box.x_m, box.y_m};
    }
    Point sum;
    for (const Point& corner : overlap.all()) {
        sum.x_m += corner.x_m;
        sum.y_m += corner.y_m;
    }
    const auto count = static_cast<double>(overlap.count);
    return {sum.x_m / count, sum.y_m / count};
}

}  // namespace

bool valid(const Solids& solids) noexcept {
    if (solids.count > solids.at.size()) {
        return false;
    }
    return std::ranges::all_of(std::span{solids.at}.first(solids.count), [](const Solid& solid) {
        return std::isfinite(solid.x_m) && std::isfinite(solid.y_m) &&
               std::abs(solid.heading_rad) <= std::numbers::pi && std::isfinite(solid.length_m) &&
               std::isfinite(solid.width_m) && solid.length_m > 0.0 && solid.width_m > 0.0;
    });
}

Box box_of(const Solid& solid) noexcept {
    return {.x_m = solid.x_m,
            .y_m = solid.y_m,
            .heading = math::sin_cos_any(solid.heading_rad),
            .half_length_m = 0.5 * solid.length_m,
            .half_width_m = 0.5 * solid.width_m};
}

std::optional<Contact> contact(const Box& box, const Box& other) noexcept {
    const double dx_m = box.x_m - other.x_m;
    const double dy_m = box.y_m - other.y_m;
    // Nearly always they are far apart: the circle round the box (a little
    // over it, so no square root) clear of a side of the other settles it.
    const double round_m = box.half_length_m + box.half_width_m;
    const double along_m = dx_m * other.heading.cos + dy_m * other.heading.sin;
    const double across_m = dy_m * other.heading.cos - dx_m * other.heading.sin;
    if (std::abs(across_m) >= other.half_width_m + round_m ||
        std::abs(along_m) >= other.half_length_m + round_m) {
        return std::nullopt;
    }
    // The other's sides first: against a long fence its own side is the way
    // out, also when a side of the box is as short a way.
    const std::array<Point, 4> axes{{{other.heading.cos, other.heading.sin},
                                     {-other.heading.sin, other.heading.cos},
                                     {box.heading.cos, box.heading.sin},
                                     {-box.heading.sin, box.heading.cos}}};
    Contact out;
    bool first = true;
    for (const Point& axis : axes) {
        const double apart_m = dx_m * axis.x_m + dy_m * axis.y_m;
        const double depth_m = half_reach_m(box, axis.x_m, axis.y_m) +
                               half_reach_m(other, axis.x_m, axis.y_m) - std::abs(apart_m);
        if (depth_m <= 0.0) {
            return std::nullopt;
        }
        if (first || depth_m < out.depth_m) {
            const double side = apart_m < 0.0 ? -1.0 : 1.0;
            out.normal_x = side * axis.x_m;
            out.normal_y = side * axis.y_m;
            out.depth_m = depth_m;
            first = false;
        }
    }
    const Point middle = middle_of_overlap(box, other);
    out.x_m = middle.x_m;
    out.y_m = middle.y_m;
    return out;
}

}  // namespace tp::collision
