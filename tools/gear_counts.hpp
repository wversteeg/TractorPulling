#pragma once

#include "tp/core/driveline/driveline.hpp"

#include <array>
#include <cstddef>
#include <span>
#include <sstream>
#include <string>

namespace tp::tools {

// How many pullers chose each gear, lowest gear first: "4x5 9x7 1x8" is four
// in 5th, nine in 7th and one in 8th. A gear is numbered from 1 to
// driveline::kMaxGears.
inline std::string gear_counts(std::span<const int> chosen) {
    std::array<int, driveline::kMaxGears + 1> counts{};
    for (const int gear : chosen) {
        ++counts.at(static_cast<std::size_t>(gear));
    }
    std::ostringstream out;
    for (std::size_t gear = 1; gear < counts.size(); ++gear) {
        if (counts.at(gear) > 0) {
            out << (out.tellp() > 0 ? " " : "") << counts.at(gear) << 'x' << gear;
        }
    }
    return out.str();
}

}  // namespace tp::tools
