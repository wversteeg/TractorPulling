#include "gear_counts.hpp"

#include "tp/core/driveline/driveline.hpp"

#include <gtest/gtest.h>

#include <array>
#include <stdexcept>

namespace tp::tools {
namespace {

// Every gear a gearbox can have is counted, the highest too.
TEST(GearCounts, CountsEveryGearThereCanBe) {
    EXPECT_EQ(gear_counts(std::array{7, 5, 8, 7, 5, 7}), "2x5 3x7 1x8");
    EXPECT_EQ(gear_counts(std::array{static_cast<int>(driveline::kMaxGears), 1}), "1x1 1x16");
    EXPECT_EQ(gear_counts({}), "");
}

TEST(GearCounts, RefusesAGearThereCannotBe) {
    EXPECT_THROW(gear_counts(std::array{static_cast<int>(driveline::kMaxGears) + 1}),
                 std::out_of_range);
    EXPECT_THROW(gear_counts(std::array{-1}), std::out_of_range);
}

}  // namespace
}  // namespace tp::tools
